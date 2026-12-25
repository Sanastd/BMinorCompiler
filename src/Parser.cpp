#include "parser/Parser.hpp"
#include "lexer/Lexer.hpp"
#include <algorithm>
#include <iostream>

namespace bminor {

Parser::Parser(std::vector<Token> tokens, DiagnosticEngine& diagnostics)
    : m_tokens(std::move(tokens)), m_diag(diagnostics) {}

const Token& Parser::peek(size_t offset) const {
    if (m_current + offset >= m_tokens.size()) {
        return m_tokens.back(); // Last token is END_OF_FILE
    }
    return m_tokens[m_current + offset];
}

const Token& Parser::previous() const {
    if (m_current == 0) return m_tokens.front();
    return m_tokens[m_current - 1];
}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::END_OF_FILE;
}

const Token& Parser::advance() {
    if (!isAtEnd()) {
        ++m_current;
    }
    return previous();
}

bool Parser::check(TokenType type) const {
    if (isAtEnd()) return type == TokenType::END_OF_FILE;
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (check(type)) {
        advance();
        return true;
    }
    return false;
}

size_t Parser::tokenLength(const Token& tok) {
    return std::max<size_t>(1, tok.lexeme.size());
}

SourceLocation Parser::tokenEndLoc(const Token& tok) {
    size_t len = tokenLength(tok);
    return SourceLocation(tok.location.filename, tok.location.line,
                          tok.location.column + len - 1,
                          tok.location.byteOffset + len);
}

const Token& Parser::consume(TokenType type, const std::string& errorMessage) {
    if (check(type)) {
        return advance();
    }
    m_diag.error(peek().location,
                 errorMessage + "; found '" + peek().lexeme + "' (" + tokenTypeToString(peek().type) + ")",
                 tokenLength(peek()), DiagnosticPhase::Parser);
    return peek();
}

std::unique_ptr<Program> Parser::parseProgram() {
    SourceLocation startLoc = peek().location;
    size_t startIdx = peek().tokenIndex;
    std::vector<std::unique_ptr<Decl>> declarations;

    while (!isAtEnd()) {
        auto decl = parseDeclaration();
        if (decl) {
            declarations.push_back(std::move(decl));
        } else {
            synchronizeDeclaration();
        }
    }

    auto prog = std::make_unique<Program>(std::move(declarations), startLoc, startIdx);
    const Token& eofTok = m_tokens.back();
    prog->setEndLoc(SourceLocation(eofTok.location.filename, eofTok.location.line + 1, 1, eofTok.location.byteOffset));
    return prog;
}

std::unique_ptr<Decl> Parser::parseDeclaration() {
    if (!check(TokenType::IDENTIFIER)) {
        m_diag.error(peek().location,
                     "Expected identifier to begin declaration; found '" +
                     peek().lexeme + "' (" + tokenTypeToString(peek().type) + ")",
                     tokenLength(peek()), DiagnosticPhase::Parser);
        advance();
        return nullptr;
    }

    Token idTok = advance();
    if (!match(TokenType::COLON)) {
        m_diag.error(peek().location,
                     "Expected ':' after identifier in declaration; found '" + peek().lexeme + "'",
                     tokenLength(peek()), DiagnosticPhase::Parser);
        return nullptr;
    }

    auto type = parseType();
    if (!type) {
        return nullptr;
    }

    if (type->kind == TypeKind::FUNCTION) {
        // Retain parameters inside TypeNode AND share them cleanly with FuncDecl
        std::vector<std::shared_ptr<Param>> funcParams = type->params;

        if (match(TokenType::ASSIGN)) {
            // Function definition
            if (!check(TokenType::LBRACE)) {
                m_diag.error(peek().location,
                             "Expected '{' to begin function body; found '" + peek().lexeme + "'",
                             tokenLength(peek()), DiagnosticPhase::Parser);
                return nullptr;
            }
            auto body = parseBlockStmt();
            SourceLocation endLoc = body ? body->endLoc : tokenEndLoc(previous());
            if (match(TokenType::SEMICOLON)) {
                endLoc = tokenEndLoc(previous());
            }
            auto funcDecl = std::make_unique<FuncDecl>(
                std::make_unique<Identifier>(idTok.lexeme, idTok.location, idTok.tokenIndex),
                type,
                std::move(funcParams),
                std::move(body),
                idTok.location,
                idTok.tokenIndex
            );
            funcDecl->setEndLoc(endLoc);
            return funcDecl;
        } else if (match(TokenType::SEMICOLON)) {
            // Function prototype
            SourceLocation endLoc = tokenEndLoc(previous());
            auto funcDecl = std::make_unique<FuncDecl>(
                std::make_unique<Identifier>(idTok.lexeme, idTok.location, idTok.tokenIndex),
                type,
                std::move(funcParams),
                nullptr,
                idTok.location,
                idTok.tokenIndex
            );
            funcDecl->setEndLoc(endLoc);
            return funcDecl;
        } else {
            m_diag.error(peek().location,
                         "Expected '=' with function body or ';' for function prototype; found '" +
                         peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }
    } else {
        // Variable declaration
        std::unique_ptr<Expr> init = nullptr;
        if (match(TokenType::ASSIGN)) {
            init = parseExpression();
        }

        if (!match(TokenType::SEMICOLON)) {
            m_diag.error(peek().location,
                         "Expected ';' after variable declaration; found '" + peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }

        SourceLocation endLoc = tokenEndLoc(previous());
        auto varDecl = std::make_unique<VarDecl>(
            std::make_unique<Identifier>(idTok.lexeme, idTok.location, idTok.tokenIndex),
            type,
            std::move(init),
            idTok.location,
            idTok.tokenIndex
        );
        varDecl->setEndLoc(endLoc);
        return varDecl;
    }
}

std::shared_ptr<Param> Parser::parseParam() {
    if (!check(TokenType::IDENTIFIER)) {
        m_diag.error(peek().location,
                     "Expected parameter identifier; found '" + peek().lexeme + "'",
                     tokenLength(peek()), DiagnosticPhase::Parser);
        return nullptr;
    }
    Token idTok = advance();

    if (!match(TokenType::COLON)) {
        m_diag.error(peek().location,
                     "Expected ':' after parameter identifier; found '" + peek().lexeme + "'",
                     tokenLength(peek()), DiagnosticPhase::Parser);
        return nullptr;
    }

    auto type = parseType();
    if (!type) {
        return nullptr;
    }

    auto param = std::make_shared<Param>(
        std::make_unique<Identifier>(idTok.lexeme, idTok.location, idTok.tokenIndex),
        type,
        idTok.location,
        idTok.tokenIndex
    );
    param->setEndLoc(type->endLoc);
    return param;
}

std::shared_ptr<TypeNode> Parser::parseType() {
    SourceLocation loc = peek().location;

    if (match(TokenType::KW_INTEGER)) {
        auto t = TypeNode::createPrimitive(TypeKind::INTEGER, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }
    if (match(TokenType::KW_BOOLEAN)) {
        auto t = TypeNode::createPrimitive(TypeKind::BOOLEAN, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }
    if (match(TokenType::KW_CHAR)) {
        auto t = TypeNode::createPrimitive(TypeKind::CHAR, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }
    if (match(TokenType::KW_STRING)) {
        auto t = TypeNode::createPrimitive(TypeKind::STRING, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }
    if (match(TokenType::KW_VOID)) {
        auto t = TypeNode::createPrimitive(TypeKind::VOID, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }
    if (match(TokenType::KW_AUTO)) {
        auto t = TypeNode::createPrimitive(TypeKind::AUTO, loc);
        t->setEndLoc(tokenEndLoc(previous()));
        return t;
    }

    if (match(TokenType::KW_ARRAY)) {
        if (!match(TokenType::LBRACKET)) {
            m_diag.error(peek().location,
                         "Expected '[' after 'array'; found '" + peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }
        std::unique_ptr<Expr> sizeExpr = nullptr;
        if (!check(TokenType::RBRACKET)) {
            sizeExpr = parseExpression();
        }
        if (!match(TokenType::RBRACKET)) {
            m_diag.error(peek().location,
                         "Expected ']' after array size; found '" + peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }
        auto elemType = parseType();
        if (!elemType) return nullptr;
        SourceLocation endLoc = elemType->endLoc;
        auto arrType = TypeNode::createArray(std::move(elemType), std::move(sizeExpr), loc);
        arrType->setEndLoc(endLoc);
        return arrType;
    }

    if (match(TokenType::KW_FUNCTION)) {
        auto retType = parseType();
        if (!retType) return nullptr;

        if (!match(TokenType::LPAREN)) {
            m_diag.error(peek().location,
                         "Expected '(' after function return type; found '" + peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }

        std::vector<std::shared_ptr<Param>> params;
        if (!check(TokenType::RPAREN)) {
            do {
                auto p = parseParam();
                if (p) {
                    params.push_back(std::move(p));
                } else {
                    return nullptr;
                }
            } while (match(TokenType::COMMA));
        }

        if (!match(TokenType::RPAREN)) {
            m_diag.error(peek().location,
                         "Expected ')' after parameter list; found '" + peek().lexeme + "'",
                         tokenLength(peek()), DiagnosticPhase::Parser);
            return nullptr;
        }

        SourceLocation endLoc = tokenEndLoc(previous());
        auto funcType = TypeNode::createFunction(std::move(retType), std::move(params), loc);
        funcType->setEndLoc(endLoc);
        return funcType;
    }

    m_diag.error(peek().location,
                 "Expected type name; found '" + peek().lexeme + "' (" +
                 tokenTypeToString(peek().type) + ")",
                 tokenLength(peek()), DiagnosticPhase::Parser);
    return nullptr;
}

std::unique_ptr<Stmt> Parser::parseStatement() {
    if (check(TokenType::LBRACE)) {
        return parseBlockStmt();
    }
    if (check(TokenType::KW_IF)) {
        return parseIfStmt();
    }
    if (check(TokenType::KW_FOR)) {
        return parseForStmt();
    }
    if (check(TokenType::KW_WHILE)) {
        return parseWhileStmt();
    }
    if (check(TokenType::KW_RETURN)) {
        return parseReturnStmt();
    }
    if (check(TokenType::KW_PRINT)) {
        return parsePrintStmt();
    }

    // Local variable declaration (Lookahead 2)
    if (check(TokenType::IDENTIFIER) && peek(1).type == TokenType::COLON) {
        return parseDeclaration();
    }

    // Empty statement ';'
    if (match(TokenType::SEMICOLON)) {
        auto stmt = std::make_unique<ExprStmt>(nullptr, previous().location, previous().tokenIndex);
        stmt->setEndLoc(tokenEndLoc(previous()));
        return stmt;
    }

    return parseExprStmt();
}

std::unique_ptr<BlockStmt> Parser::parseBlockStmt() {
    Token lbrace = consume(TokenType::LBRACE, "Expected '{'");
    std::vector<std::unique_ptr<Stmt>> stmts;

    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        auto s = parseStatement();
        if (s) {
            stmts.push_back(std::move(s));
        } else {
            synchronizeStatement();
        }
    }

    SourceLocation endLoc;
    if (check(TokenType::RBRACE)) {
        Token rbrace = advance();
        endLoc = tokenEndLoc(rbrace);
    } else {
        m_diag.error(peek().location,
                     "Expected '}' after block; found '" + peek().lexeme + "' (" +
                     tokenTypeToString(peek().type) + ")",
                     tokenLength(peek()), DiagnosticPhase::Parser);
        // Extend unclosed block span past EOF so IntelliSense still resolves cursor inside it
        endLoc = SourceLocation(peek().location.filename, peek().location.line + 1, 1, peek().location.byteOffset);
    }

    auto block = std::make_unique<BlockStmt>(std::move(stmts), lbrace.location, lbrace.tokenIndex);
    block->setEndLoc(endLoc);
    return block;
}

std::unique_ptr<IfStmt> Parser::parseIfStmt() {
    Token ifTok = advance(); // Consume 'if'
    consume(TokenType::LPAREN, "Expected '(' after 'if'");
    auto cond = parseExpression();
    consume(TokenType::RPAREN, "Expected ')' after if-condition");

    auto thenBranch = parseStatement();
    std::unique_ptr<Stmt> elseBranch = nullptr;

    // Resolve dangling else: associate with closest open 'if'
    if (match(TokenType::KW_ELSE)) {
        elseBranch = parseStatement();
    }

    SourceLocation endLoc = tokenEndLoc(previous());
    if (elseBranch) endLoc = elseBranch->endLoc;
    else if (thenBranch) endLoc = thenBranch->endLoc;

    auto stmt = std::make_unique<IfStmt>(std::move(cond), std::move(thenBranch), std::move(elseBranch),
                                         ifTok.location, ifTok.tokenIndex);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<ForStmt> Parser::parseForStmt() {
    Token forTok = advance(); // Consume 'for'
    consume(TokenType::LPAREN, "Expected '(' after 'for'");

    std::unique_ptr<Expr> init = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        init = parseExpression();
    }
    consume(TokenType::SEMICOLON, "Expected ';' after for-init");

    std::unique_ptr<Expr> cond = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        cond = parseExpression();
    }
    consume(TokenType::SEMICOLON, "Expected ';' after for-condition");

    std::unique_ptr<Expr> step = nullptr;
    if (!check(TokenType::RPAREN)) {
        step = parseExpression();
    }
    consume(TokenType::RPAREN, "Expected ')' after for-step");

    auto body = parseStatement();
    SourceLocation endLoc = body ? body->endLoc : tokenEndLoc(previous());
    auto stmt = std::make_unique<ForStmt>(std::move(init), std::move(cond), std::move(step),
                                          std::move(body), forTok.location, forTok.tokenIndex);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<WhileStmt> Parser::parseWhileStmt() {
    Token whileTok = advance(); // Consume 'while'
    consume(TokenType::LPAREN, "Expected '(' after 'while'");
    auto cond = parseExpression();
    consume(TokenType::RPAREN, "Expected ')' after while-condition");

    auto body = parseStatement();
    SourceLocation endLoc = body ? body->endLoc : tokenEndLoc(previous());
    auto stmt = std::make_unique<WhileStmt>(std::move(cond), std::move(body),
                                            whileTok.location, whileTok.tokenIndex);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<ReturnStmt> Parser::parseReturnStmt() {
    Token retTok = advance(); // Consume 'return'
    std::unique_ptr<Expr> expr = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        expr = parseExpression();
    }
    SourceLocation endLoc = expr ? expr->endLoc : tokenEndLoc(retTok);
    if (check(TokenType::SEMICOLON)) {
        endLoc = tokenEndLoc(advance());
    } else {
        consume(TokenType::SEMICOLON, "Expected ';' after return");
    }
    auto stmt = std::make_unique<ReturnStmt>(std::move(expr), retTok.location, retTok.tokenIndex);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<PrintStmt> Parser::parsePrintStmt() {
    Token printTok = advance(); // Consume 'print'
    std::vector<std::unique_ptr<Expr>> args;

    if (!check(TokenType::SEMICOLON)) {
        do {
            auto arg = parseExpression();
            if (arg) {
                args.push_back(std::move(arg));
            }
        } while (match(TokenType::COMMA));
    }

    SourceLocation endLoc = tokenEndLoc(previous());
    if (check(TokenType::SEMICOLON)) {
        endLoc = tokenEndLoc(advance());
    } else {
        consume(TokenType::SEMICOLON, "Expected ';' after print statement");
    }
    auto stmt = std::make_unique<PrintStmt>(std::move(args), printTok.location, printTok.tokenIndex);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<ExprStmt> Parser::parseExprStmt() {
    auto expr = parseExpression();
    if (!expr) {
        return nullptr;
    }
    SourceLocation startLoc = expr->loc;
    size_t startIdx = expr->tokenIndex;
    SourceLocation endLoc = expr->endLoc;
    if (check(TokenType::SEMICOLON)) {
        endLoc = tokenEndLoc(advance());
    } else {
        consume(TokenType::SEMICOLON, "Expected ';' after expression");
    }
    auto stmt = std::make_unique<ExprStmt>(std::move(expr), startLoc, startIdx);
    stmt->setEndLoc(endLoc);
    return stmt;
}

std::unique_ptr<Expr> Parser::parseExpression() {
    return parseAssignment();
}

std::unique_ptr<Expr> Parser::parseAssignment() {
    auto lhs = parseLogicalOr();
    if (!lhs) return nullptr;

    if (match(TokenType::ASSIGN)) {
        Token assignTok = previous();
        auto rhs = parseAssignment(); // Right-associative recursion
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        auto node = std::make_unique<AssignExpr>(std::move(lhs), std::move(rhs),
                                                 assignTok.location, assignTok.tokenIndex);
        node->setEndLoc(endLoc);
        return node;
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseLogicalOr() {
    auto lhs = parseLogicalAnd();
    if (!lhs) return nullptr;

    while (match(TokenType::LOGICAL_OR)) {
        Token opTok = previous();
        auto rhs = parseLogicalAnd();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseLogicalAnd() {
    auto lhs = parseEquality();
    if (!lhs) return nullptr;

    while (match(TokenType::LOGICAL_AND)) {
        Token opTok = previous();
        auto rhs = parseEquality();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseEquality() {
    auto lhs = parseRelational();
    if (!lhs) return nullptr;

    while (check(TokenType::EQUAL) || check(TokenType::NOT_EQUAL)) {
        Token opTok = advance();
        auto rhs = parseRelational();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseRelational() {
    auto lhs = parseAdditive();
    if (!lhs) return nullptr;

    while (check(TokenType::LESS) || check(TokenType::LESS_EQUAL) ||
           check(TokenType::GREATER) || check(TokenType::GREATER_EQUAL)) {
        Token opTok = advance();
        auto rhs = parseAdditive();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseAdditive() {
    auto lhs = parseMultiplicative();
    if (!lhs) return nullptr;

    while (check(TokenType::PLUS) || check(TokenType::MINUS)) {
        Token opTok = advance();
        auto rhs = parseMultiplicative();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseMultiplicative() {
    auto lhs = parseExponentiation();
    if (!lhs) return nullptr;

    while (check(TokenType::STAR) || check(TokenType::SLASH) || check(TokenType::PERCENT)) {
        Token opTok = advance();
        auto rhs = parseExponentiation();
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        lhs = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                           opTok.location, opTok.tokenIndex);
        lhs->setEndLoc(endLoc);
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseExponentiation() {
    auto lhs = parseUnary();
    if (!lhs) return nullptr;

    if (match(TokenType::CARET)) {
        Token opTok = previous();
        auto rhs = parseExponentiation(); // Right-associative recursion
        if (!rhs) return nullptr;
        SourceLocation endLoc = rhs->endLoc;
        auto node = std::make_unique<BinaryExpr>(opTok.type, std::move(lhs), std::move(rhs),
                                                 opTok.location, opTok.tokenIndex);
        node->setEndLoc(endLoc);
        return node;
    }

    return lhs;
}

std::unique_ptr<Expr> Parser::parseUnary() {
    if (check(TokenType::MINUS) || check(TokenType::LOGICAL_NOT)) {
        Token opTok = advance();
        auto operand = parseUnary(); // Right-associative prefix recursion
        if (!operand) return nullptr;
        SourceLocation endLoc = operand->endLoc;
        auto node = std::make_unique<UnaryExpr>(opTok.type, std::move(operand),
                                                opTok.location, opTok.tokenIndex);
        node->setEndLoc(endLoc);
        return node;
    }

    return parsePostfix();
}

std::unique_ptr<Expr> Parser::parsePostfix() {
    auto expr = parsePrimary();
    if (!expr) return nullptr;

    while (true) {
        if (match(TokenType::INCREMENT)) {
            Token opTok = previous();
            auto post = std::make_unique<PostfixExpr>(TokenType::INCREMENT, std::move(expr),
                                                      opTok.location, opTok.tokenIndex);
            post->setEndLoc(tokenEndLoc(opTok));
            expr = std::move(post);
        } else if (match(TokenType::DECREMENT)) {
            Token opTok = previous();
            auto post = std::make_unique<PostfixExpr>(TokenType::DECREMENT, std::move(expr),
                                                      opTok.location, opTok.tokenIndex);
            post->setEndLoc(tokenEndLoc(opTok));
            expr = std::move(post);
        } else if (match(TokenType::LBRACKET)) {
            Token bracketTok = previous();
            auto index = parseExpression();
            SourceLocation endLoc = index ? index->endLoc : tokenEndLoc(bracketTok);
            if (check(TokenType::RBRACKET)) {
                endLoc = tokenEndLoc(advance());
            } else {
                consume(TokenType::RBRACKET, "Expected ']' after array index");
            }
            auto arrIdx = std::make_unique<ArrayIndexExpr>(std::move(expr), std::move(index),
                                                           bracketTok.location, bracketTok.tokenIndex);
            arrIdx->setEndLoc(endLoc);
            expr = std::move(arrIdx);
        } else if (match(TokenType::LPAREN)) {
            Token parenTok = previous();
            std::vector<std::unique_ptr<Expr>> args;
            std::vector<SourceLocation> commaLocs;
            if (!check(TokenType::RPAREN) && !isAtEnd()) {
                while (true) {
                    if (check(TokenType::RPAREN) || check(TokenType::SEMICOLON) ||
                        check(TokenType::RBRACE) || isAtEnd()) {
                        break;
                    }
                    auto arg = parseExpression();
                    if (arg) {
                        args.push_back(std::move(arg));
                    } else {
                        break;
                    }
                    if (match(TokenType::COMMA)) {
                        commaLocs.push_back(previous().location);
                    } else {
                        break;
                    }
                }
            }
            SourceLocation endLoc = tokenEndLoc(previous());
            if (check(TokenType::RPAREN)) {
                endLoc = tokenEndLoc(advance());
            } else {
                consume(TokenType::RPAREN, "Expected ')' after function arguments");
            }
            auto call = std::make_unique<CallExpr>(std::move(expr), std::move(args),
                                                   parenTok.location, parenTok.tokenIndex);
            call->commaLocs = std::move(commaLocs);
            call->setEndLoc(endLoc);
            expr = std::move(call);
        } else {
            break;
        }
    }

    return expr;
}

std::unique_ptr<Expr> Parser::parsePrimary() {
    if (check(TokenType::IDENTIFIER)) {
        Token tok = advance();
        return std::make_unique<Identifier>(tok.lexeme, tok.location, tok.tokenIndex);
    }

    if (check(TokenType::INT_LITERAL)) {
        Token tok = advance();
        int64_t val = 0;
        try {
            val = std::stoll(tok.lexeme);
        } catch (...) {
            val = 0;
        }
        return std::make_unique<IntLiteral>(val, tok.lexeme, tok.location, tok.tokenIndex);
    }

    if (check(TokenType::BOOL_LITERAL)) {
        Token tok = advance();
        return std::make_unique<BoolLiteral>(tok.lexeme == "true", tok.location, tok.tokenIndex);
    }

    if (check(TokenType::CHAR_LITERAL)) {
        Token tok = advance();
        char val = Lexer::unescapeChar(tok.lexeme);
        return std::make_unique<CharLiteral>(val, tok.lexeme, tok.location, tok.tokenIndex);
    }

    if (check(TokenType::STRING_LITERAL)) {
        Token tok = advance();
        std::string val = Lexer::unescapeString(tok.lexeme);
        return std::make_unique<StringLiteral>(std::move(val), tok.lexeme, tok.location, tok.tokenIndex);
    }

    if (match(TokenType::LPAREN)) {
        auto expr = parseExpression();
        consume(TokenType::RPAREN, "Expected ')' after grouping expression");
        return expr;
    }

    if (check(TokenType::LBRACE)) {
        return parseArrayInit();
    }

    m_diag.error(peek().location,
                 "Unexpected token in expression: '" + peek().lexeme + "' (" +
                 tokenTypeToString(peek().type) + ")",
                 tokenLength(peek()), DiagnosticPhase::Parser);
    advance(); // Advance past the unexpected token to prevent infinite loops
    return nullptr;
}

std::unique_ptr<ArrayInitExpr> Parser::parseArrayInit() {
    Token lbrace = consume(TokenType::LBRACE, "Expected '{' to begin array initializer");
    std::vector<std::unique_ptr<Expr>> elements;

    if (!check(TokenType::RBRACE)) {
        do {
            auto elem = parseExpression();
            if (elem) {
                elements.push_back(std::move(elem));
            }
        } while (match(TokenType::COMMA));
    }

    SourceLocation endLoc = tokenEndLoc(previous());
    if (check(TokenType::RBRACE)) {
        endLoc = tokenEndLoc(advance());
    } else {
        consume(TokenType::RBRACE, "Expected '}' to close array initializer");
    }

    auto init = std::make_unique<ArrayInitExpr>(std::move(elements), lbrace.location, lbrace.tokenIndex);
    init->setEndLoc(endLoc);
    return init;
}

void Parser::synchronizeDeclaration() {
    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON) {
            return;
        }
        if (check(TokenType::RBRACE)) {
            advance();
            return;
        }
        if (check(TokenType::IDENTIFIER) && peek(1).type == TokenType::COLON) {
            return;
        }
        if (check(TokenType::KW_FUNCTION)) {
            return;
        }
        advance();
    }
}

void Parser::synchronizeStatement() {
    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON) {
            return;
        }
        if (check(TokenType::RBRACE)) {
            return; // Don't consume '}', leave it for enclosing block to close
        }
        switch (peek().type) {
            case TokenType::KW_IF:
            case TokenType::KW_FOR:
            case TokenType::KW_WHILE:
            case TokenType::KW_RETURN:
            case TokenType::KW_PRINT:
            case TokenType::LBRACE:
                return;
            case TokenType::IDENTIFIER:
                if (peek(1).type == TokenType::COLON) {
                    return;
                }
                break;
            default:
                break;
        }
        advance();
    }
}

} // namespace bminor
