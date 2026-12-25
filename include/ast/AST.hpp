#ifndef BMINOR_AST_HPP
#define BMINOR_AST_HPP

#include "common/SourceLocation.hpp"
#include "lexer/Token.hpp"
#include <string>
#include <vector>
#include <memory>
#include <sstream>

namespace bminor {

// Forward declarations
class ASTVisitor;
struct TypeInfo; // Phase 2 Semantic Analysis
struct Symbol;   // Phase 2 Symbol Table

class ASTNode;
class Stmt;
class Decl;
class Expr;
class Program;
class VarDecl;
class FuncDecl;
class Param;
class TypeNode;
class BlockStmt;
class IfStmt;
class ForStmt;
class WhileStmt;
class ReturnStmt;
class PrintStmt;
class ExprStmt;
class AssignExpr;
class BinaryExpr;
class UnaryExpr;
class PostfixExpr;
class CallExpr;
class ArrayIndexExpr;
class ArrayInitExpr;
class Identifier;
class IntLiteral;
class BoolLiteral;
class CharLiteral;
class StringLiteral;

// ============================================================================
// Visitor Interface
// ============================================================================
class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    virtual void visit(Program& node) = 0;
    virtual void visit(VarDecl& node) = 0;
    virtual void visit(FuncDecl& node) = 0;
    virtual void visit(Param& node) = 0;
    virtual void visit(TypeNode& node) = 0;

    virtual void visit(BlockStmt& node) = 0;
    virtual void visit(IfStmt& node) = 0;
    virtual void visit(ForStmt& node) = 0;
    virtual void visit(WhileStmt& node) = 0;
    virtual void visit(ReturnStmt& node) = 0;
    virtual void visit(PrintStmt& node) = 0;
    virtual void visit(ExprStmt& node) = 0;

    virtual void visit(AssignExpr& node) = 0;
    virtual void visit(BinaryExpr& node) = 0;
    virtual void visit(UnaryExpr& node) = 0;
    virtual void visit(PostfixExpr& node) = 0;
    virtual void visit(CallExpr& node) = 0;
    virtual void visit(ArrayIndexExpr& node) = 0;
    virtual void visit(ArrayInitExpr& node) = 0;

    virtual void visit(Identifier& node) = 0;
    virtual void visit(IntLiteral& node) = 0;
    virtual void visit(BoolLiteral& node) = 0;
    virtual void visit(CharLiteral& node) = 0;
    virtual void visit(StringLiteral& node) = 0;
};

// ============================================================================
// Base AST Node
// ============================================================================
class ASTNode {
public:
    SourceLocation loc;
    SourceLocation endLoc;
    size_t tokenIndex{0};                              // Index in full token stream
    std::shared_ptr<TypeInfo> typeAnnotation{nullptr}; // Populated in Phase 2
    Symbol* resolvedSymbol{nullptr};                   // Populated in Phase 2
    void* customAnnotation{nullptr};                   // Reserved for Phase 2/3

    explicit ASTNode(SourceLocation l, size_t tIdx = 0)
        : loc(l), endLoc(std::move(l)), tokenIndex(tIdx) {}
    virtual ~ASTNode() = default;

    SourceSpan span() const {
        return SourceSpan(loc, endLoc.line > 0 ? endLoc : loc);
    }

    void setEndLoc(SourceLocation e) {
        endLoc = std::move(e);
    }

    virtual void accept(ASTVisitor& visitor) = 0;
};

// Base class for Statements
class Stmt : public ASTNode {
public:
    explicit Stmt(SourceLocation l, size_t tIdx = 0) : ASTNode(std::move(l), tIdx) {}
};

// Base class for Expressions
class Expr : public ASTNode {
public:
    explicit Expr(SourceLocation l, size_t tIdx = 0) : ASTNode(std::move(l), tIdx) {}
};

// Base class for Declarations (which can also act as statements)
class Decl : public Stmt {
public:
    explicit Decl(SourceLocation l, size_t tIdx = 0) : Stmt(std::move(l), tIdx) {}
};

// ============================================================================
// Types
// ============================================================================
enum class TypeKind {
    INTEGER,
    BOOLEAN,
    CHAR,
    STRING,
    VOID,
    AUTO,
    ARRAY,
    FUNCTION
};

const char* typeKindToString(TypeKind kind);

class TypeNode : public ASTNode {
public:
    TypeKind kind;
    // For ARRAY:
    std::shared_ptr<TypeNode> elementType;
    std::unique_ptr<Expr> sizeExpr; // May be null for unsized array (e.g., parameter)

    // For FUNCTION:
    std::shared_ptr<TypeNode> returnType;
    std::vector<std::shared_ptr<Param>> params;

    explicit TypeNode(TypeKind k, SourceLocation l)
        : ASTNode(std::move(l)), kind(k) {}

    static std::shared_ptr<TypeNode> createPrimitive(TypeKind k, SourceLocation l) {
        return std::make_shared<TypeNode>(k, std::move(l));
    }

    static std::shared_ptr<TypeNode> createArray(std::shared_ptr<TypeNode> elemType,
                                                 std::unique_ptr<Expr> size,
                                                 SourceLocation l) {
        auto node = std::make_shared<TypeNode>(TypeKind::ARRAY, std::move(l));
        node->elementType = std::move(elemType);
        node->sizeExpr = std::move(size);
        return node;
    }

    static std::shared_ptr<TypeNode> createFunction(std::shared_ptr<TypeNode> retType,
                                                    std::vector<std::shared_ptr<Param>> parameters,
                                                    SourceLocation l) {
        auto node = std::make_shared<TypeNode>(TypeKind::FUNCTION, std::move(l));
        node->returnType = std::move(retType);
        node->params = std::move(parameters);
        return node;
    }

    std::string toString() const;
    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

// ============================================================================
// Identifiers and Leaf Literals
// ============================================================================
class Identifier : public Expr {
public:
    std::string name;

    Identifier(std::string n, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), name(std::move(n)) {
        if (!name.empty()) {
            endLoc = SourceLocation::advanceColumns(loc, name.size() - 1);
        }
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class IntLiteral : public Expr {
public:
    int64_t value{0};
    std::string rawLexeme;

    IntLiteral(int64_t val, std::string raw, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), value(val), rawLexeme(std::move(raw)) {
        if (!rawLexeme.empty()) {
            endLoc = SourceLocation::advanceColumns(loc, rawLexeme.size() - 1);
        }
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class BoolLiteral : public Expr {
public:
    bool value{false};

    BoolLiteral(bool val, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), value(val) {
        size_t len = value ? 4 : 5;
        endLoc = SourceLocation::advanceColumns(loc, len - 1);
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class CharLiteral : public Expr {
public:
    char value{'\0'};
    std::string rawLexeme;

    CharLiteral(char val, std::string raw, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), value(val), rawLexeme(std::move(raw)) {
        if (!rawLexeme.empty()) {
            endLoc = SourceLocation::advanceColumns(loc, rawLexeme.size() - 1);
        }
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class StringLiteral : public Expr {
public:
    std::string value;
    std::string rawLexeme;

    StringLiteral(std::string val, std::string raw, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), value(std::move(val)), rawLexeme(std::move(raw)) {
        if (!rawLexeme.empty()) {
            endLoc = SourceLocation::advanceColumns(loc, rawLexeme.size() - 1);
        }
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

// ============================================================================
// Expressions
// ============================================================================
class AssignExpr : public Expr {
public:
    std::unique_ptr<Expr> lhs;
    std::unique_ptr<Expr> rhs;
    SourceLocation opLoc;

    AssignExpr(std::unique_ptr<Expr> left, std::unique_ptr<Expr> right, SourceLocation l, size_t tIdx = 0)
        : Expr(left ? left->loc : l, tIdx), lhs(std::move(left)), rhs(std::move(right)), opLoc(std::move(l)) {
        if (rhs) endLoc = rhs->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class BinaryExpr : public Expr {
public:
    TokenType op;
    std::unique_ptr<Expr> lhs;
    std::unique_ptr<Expr> rhs;
    SourceLocation opLoc;

    BinaryExpr(TokenType o, std::unique_ptr<Expr> left, std::unique_ptr<Expr> right, SourceLocation l, size_t tIdx = 0)
        : Expr(left ? left->loc : l, tIdx), op(o), lhs(std::move(left)), rhs(std::move(right)), opLoc(std::move(l)) {
        if (rhs) endLoc = rhs->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class UnaryExpr : public Expr {
public:
    TokenType op;
    std::unique_ptr<Expr> operand;

    UnaryExpr(TokenType o, std::unique_ptr<Expr> opnd, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), op(o), operand(std::move(opnd)) {
        if (operand) endLoc = operand->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class PostfixExpr : public Expr {
public:
    TokenType op;
    std::unique_ptr<Expr> operand;
    SourceLocation opLoc;

    PostfixExpr(TokenType o, std::unique_ptr<Expr> opnd, SourceLocation l, size_t tIdx = 0)
        : Expr(opnd ? opnd->loc : l, tIdx), op(o), operand(std::move(opnd)), opLoc(l) {
        endLoc = SourceLocation::advanceColumns(opLoc, 1); // ++ or -- has length 2
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class CallExpr : public Expr {
public:
    std::unique_ptr<Expr> callee;
    std::vector<std::unique_ptr<Expr>> args;
    SourceLocation openParenLoc;
    std::vector<SourceLocation> commaLocs;

    CallExpr(std::unique_ptr<Expr> cl, std::vector<std::unique_ptr<Expr>> arguments, SourceLocation l, size_t tIdx = 0)
        : Expr(cl ? cl->loc : l, tIdx), callee(std::move(cl)), args(std::move(arguments)), openParenLoc(std::move(l)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class ArrayIndexExpr : public Expr {
public:
    std::unique_ptr<Expr> array;
    std::unique_ptr<Expr> index;
    SourceLocation lbracketLoc;

    ArrayIndexExpr(std::unique_ptr<Expr> arr, std::unique_ptr<Expr> idx, SourceLocation l, size_t tIdx = 0)
        : Expr(arr ? arr->loc : l, tIdx), array(std::move(arr)), index(std::move(idx)), lbracketLoc(std::move(l)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class ArrayInitExpr : public Expr {
public:
    std::vector<std::unique_ptr<Expr>> elements;

    ArrayInitExpr(std::vector<std::unique_ptr<Expr>> elems, SourceLocation l, size_t tIdx = 0)
        : Expr(std::move(l), tIdx), elements(std::move(elems)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

// ============================================================================
// Statements
// ============================================================================
class BlockStmt : public Stmt {
public:
    std::vector<std::unique_ptr<Stmt>> statements;

    BlockStmt(std::vector<std::unique_ptr<Stmt>> stmts, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), statements(std::move(stmts)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class ExprStmt : public Stmt {
public:
    std::unique_ptr<Expr> expr; // May be null for empty ';' statement

    ExprStmt(std::unique_ptr<Expr> e, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), expr(std::move(e)) {
        if (expr) endLoc = expr->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class IfStmt : public Stmt {
public:
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> thenBranch;
    std::unique_ptr<Stmt> elseBranch; // May be null

    IfStmt(std::unique_ptr<Expr> cond, std::unique_ptr<Stmt> thenB,
           std::unique_ptr<Stmt> elseB, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), condition(std::move(cond)),
          thenBranch(std::move(thenB)), elseBranch(std::move(elseB)) {
        if (elseBranch) endLoc = elseBranch->endLoc;
        else if (thenBranch) endLoc = thenBranch->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class ForStmt : public Stmt {
public:
    std::unique_ptr<Expr> init;
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Expr> step;
    std::unique_ptr<Stmt> body;

    ForStmt(std::unique_ptr<Expr> i, std::unique_ptr<Expr> cond,
            std::unique_ptr<Expr> s, std::unique_ptr<Stmt> b, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), init(std::move(i)), condition(std::move(cond)),
          step(std::move(s)), body(std::move(b)) {
        if (body) endLoc = body->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class WhileStmt : public Stmt {
public:
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> body;

    WhileStmt(std::unique_ptr<Expr> cond, std::unique_ptr<Stmt> b, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), condition(std::move(cond)), body(std::move(b)) {
        if (body) endLoc = body->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class ReturnStmt : public Stmt {
public:
    std::unique_ptr<Expr> expr; // May be null for void return

    ReturnStmt(std::unique_ptr<Expr> e, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), expr(std::move(e)) {
        if (expr) endLoc = expr->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class PrintStmt : public Stmt {
public:
    std::vector<std::unique_ptr<Expr>> args;

    PrintStmt(std::vector<std::unique_ptr<Expr>> arguments, SourceLocation l, size_t tIdx = 0)
        : Stmt(std::move(l), tIdx), args(std::move(arguments)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

// ============================================================================
// Parameters and Declarations
// ============================================================================
class Param : public ASTNode {
public:
    std::unique_ptr<Identifier> id;
    std::shared_ptr<TypeNode> type;

    Param(std::unique_ptr<Identifier> identifier, std::shared_ptr<TypeNode> t, SourceLocation l, size_t tIdx = 0)
        : ASTNode(std::move(l), tIdx), id(std::move(identifier)), type(std::move(t)) {
        if (type) endLoc = type->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class VarDecl : public Decl {
public:
    std::unique_ptr<Identifier> id;
    std::shared_ptr<TypeNode> type;
    std::unique_ptr<Expr> init; // May be null if uninitialized

    VarDecl(std::unique_ptr<Identifier> identifier, std::shared_ptr<TypeNode> t,
            std::unique_ptr<Expr> initialization, SourceLocation l, size_t tIdx = 0)
        : Decl(std::move(l), tIdx), id(std::move(identifier)), type(std::move(t)),
          init(std::move(initialization)) {
        if (init) endLoc = init->endLoc;
        else if (type) endLoc = type->endLoc;
    }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

class FuncDecl : public Decl {
public:
    std::unique_ptr<Identifier> id;
    std::shared_ptr<TypeNode> type;           // Function type (retains return type + params)
    std::vector<std::shared_ptr<Param>> params;
    std::unique_ptr<BlockStmt> body;          // Null if prototype

    FuncDecl(std::unique_ptr<Identifier> identifier, std::shared_ptr<TypeNode> t,
             std::vector<std::shared_ptr<Param>> parameters,
             std::unique_ptr<BlockStmt> functionBody, SourceLocation l, size_t tIdx = 0)
        : Decl(std::move(l), tIdx), id(std::move(identifier)), type(std::move(t)),
          params(std::move(parameters)), body(std::move(functionBody)) {
        if (body) endLoc = body->endLoc;
        else if (type) endLoc = type->endLoc;
    }

    bool isPrototype() const { return body == nullptr; }

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

// ============================================================================
// Program (Root Node)
// ============================================================================
class Program : public ASTNode {
public:
    std::vector<std::unique_ptr<Decl>> declarations;

    Program(std::vector<std::unique_ptr<Decl>> decls, SourceLocation l, size_t tIdx = 0)
        : ASTNode(std::move(l), tIdx), declarations(std::move(decls)) {}

    void accept(ASTVisitor& visitor) override { visitor.visit(*this); }
};

} // namespace bminor

#endif // BMINOR_AST_HPP
