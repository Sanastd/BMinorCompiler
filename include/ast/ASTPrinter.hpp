#ifndef BMINOR_AST_PRINTER_HPP
#define BMINOR_AST_PRINTER_HPP

#include "ast/AST.hpp"
#include <functional>
#include <iostream>
#include <string>

namespace bminor {

class ASTPrinter : public ASTVisitor {
public:
    explicit ASTPrinter(std::ostream& out = std::cout, bool showSemanticInfo = true);

    void print(ASTNode& node);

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
    std::ostream& m_out;
    bool m_showSemanticInfo{true};
    int m_indent{0};

    void printIndent() const;
    void printAnnotations(const ASTNode& node) const;
    void withIndent(const std::function<void()>& fn);
};

} // namespace bminor

#endif // BMINOR_AST_PRINTER_HPP
