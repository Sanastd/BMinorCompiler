#ifndef BMINOR_SEMANTIC_ANALYZER_HPP
#define BMINOR_SEMANTIC_ANALYZER_HPP

#include "ast/AST.hpp"
#include "common/Diagnostics.hpp"
#include "semantic/SymbolTable.hpp"
#include "semantic/TypeInfo.hpp"
#include <memory>
#include <string>

namespace bminor {

class SemanticAnalyzer : public ASTVisitor {
public:
    SemanticAnalyzer(SymbolTable& symbolTable, DiagnosticEngine& diagnostics);

    /// Runs the complete two-pass semantic analysis (Pass 1: global scan, Pass 2: resolution & type checking).
    void analyze(Program& program);

    // ASTVisitor overrides
    void visit(Program& node) override;
    void visit(VarDecl& node) override;
    void visit(FuncDecl& node) override;
    void visit(Param& node) override;
    void visit(TypeNode& node) override;

    void visit(BlockStmt& node) override;
    void visit(IfStmt& node) override;
    void visit(ForStmt& node) override;
    void visit(WhileStmt& node) override;
    void visit(ReturnStmt& node) override;
    void visit(PrintStmt& node) override;
    void visit(ExprStmt& node) override;

    void visit(AssignExpr& node) override;
    void visit(BinaryExpr& node) override;
    void visit(UnaryExpr& node) override;
    void visit(PostfixExpr& node) override;
    void visit(CallExpr& node) override;
    void visit(ArrayIndexExpr& node) override;
    void visit(ArrayInitExpr& node) override;

    void visit(Identifier& node) override;
    void visit(IntLiteral& node) override;
    void visit(BoolLiteral& node) override;
    void visit(CharLiteral& node) override;
    void visit(StringLiteral& node) override;

private:
    SymbolTable& m_symTable;
    DiagnosticEngine& m_diag;

    std::shared_ptr<TypeInfo> m_lastExprType;
    FuncDecl* m_currentFunc{nullptr};
    Symbol* m_currentFuncSymbol{nullptr};
    std::shared_ptr<TypeInfo> m_currentReturnType{nullptr};

    bool m_inGlobalVarInit{false};
    size_t m_currentGlobalVarOrder{0};

    // Pass 1: Register all top-level declarations before entering function bodies
    void collectGlobalDeclarations(Program& program);

    // Pass 2 helpers
    void analyzeGlobalVarDecl(VarDecl& node);
    void analyzeLocalVarDecl(VarDecl& node);
    std::shared_ptr<TypeInfo> evaluateExpr(Expr* expr);
    std::shared_ptr<TypeInfo> checkInitializer(Expr* init, const std::shared_ptr<TypeInfo>& expectedType,
                                               const std::string& targetName, const SourceLocation& errLoc,
                                               size_t errLen);
    std::shared_ptr<TypeInfo> checkArrayInitializer(ArrayInitExpr* init,
                                                    const std::shared_ptr<TypeInfo>& expectedType);
    void validateTypeNode(const TypeNode* typeNode);
    void checkUnusedVariables(const Scope* scope);

    static size_t nodeLength(const ASTNode& node);
    static const char* operatorSymbol(TokenType op);
    static FunctionSignature buildSignature(const FuncDecl& funcDecl,
                                            const std::shared_ptr<TypeInfo>& retType,
                                            const std::vector<std::shared_ptr<TypeInfo>>& paramTypes);
};

} // namespace bminor

#endif // BMINOR_SEMANTIC_ANALYZER_HPP
