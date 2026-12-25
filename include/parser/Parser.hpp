#ifndef BMINOR_PARSER_HPP
#define BMINOR_PARSER_HPP

#include "lexer/Token.hpp"
#include "ast/AST.hpp"
#include "common/Diagnostics.hpp"
#include <vector>
#include <memory>
#include <string>

namespace bminor {

class Parser {
public:
    Parser(std::vector<Token> tokens, DiagnosticEngine& diagnostics);

    /// Parses the full translation unit into a Program AST node
    std::unique_ptr<Program> parseProgram();

private:
    std::vector<Token> m_tokens;
    DiagnosticEngine& m_diag;
    size_t m_current{0};

    // Helper token stream navigation methods
    const Token& peek(size_t offset = 0) const;
    const Token& previous() const;
    bool isAtEnd() const;
    const Token& advance();
    bool check(TokenType type) const;
    bool match(TokenType type);
    const Token& consume(TokenType type, const std::string& errorMessage);

    static size_t tokenLength(const Token& tok);
    static SourceLocation tokenEndLoc(const Token& tok);

    // Parsing methods
    std::unique_ptr<Decl> parseDeclaration();
    std::shared_ptr<Param> parseParam();
    std::shared_ptr<TypeNode> parseType();

    std::unique_ptr<Stmt> parseStatement();
    std::unique_ptr<BlockStmt> parseBlockStmt();
    std::unique_ptr<IfStmt> parseIfStmt();
    std::unique_ptr<ForStmt> parseForStmt();
    std::unique_ptr<WhileStmt> parseWhileStmt();
    std::unique_ptr<ReturnStmt> parseReturnStmt();
    std::unique_ptr<PrintStmt> parsePrintStmt();
    std::unique_ptr<ExprStmt> parseExprStmt();

    std::unique_ptr<Expr> parseExpression();
    std::unique_ptr<Expr> parseAssignment();
    std::unique_ptr<Expr> parseLogicalOr();
    std::unique_ptr<Expr> parseLogicalAnd();
    std::unique_ptr<Expr> parseEquality();
    std::unique_ptr<Expr> parseRelational();
    std::unique_ptr<Expr> parseAdditive();
    std::unique_ptr<Expr> parseMultiplicative();
    std::unique_ptr<Expr> parseExponentiation();
    std::unique_ptr<Expr> parseUnary();
    std::unique_ptr<Expr> parsePostfix();
    std::unique_ptr<Expr> parsePrimary();
    std::unique_ptr<ArrayInitExpr> parseArrayInit();

    // Panic-mode error recovery
    void synchronizeDeclaration();
    void synchronizeStatement();
};

} // namespace bminor

#endif // BMINOR_PARSER_HPP
