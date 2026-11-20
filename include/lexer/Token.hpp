#ifndef BMINOR_TOKEN_HPP
#define BMINOR_TOKEN_HPP

#include "common/SourceLocation.hpp"
#include <string>
#include <string_view>

namespace bminor {

enum class TokenType {
    // End of file & Invalid
    END_OF_FILE,
    INVALID,

    // Whitespace and Comments (Trivia)
    WHITESPACE,
    COMMENT_SINGLE,
    COMMENT_BLOCK,

    // Identifiers & Literals
    IDENTIFIER,
    INT_LITERAL,
    BOOL_LITERAL,
    CHAR_LITERAL,
    STRING_LITERAL,

    // Keywords
    KW_ARRAY,
    KW_AUTO,
    KW_BOOLEAN,
    KW_CHAR,
    KW_ELSE,
    KW_FALSE,
    KW_FOR,
    KW_FUNCTION,
    KW_IF,
    KW_INTEGER,
    KW_PRINT,
    KW_RETURN,
    KW_STRING,
    KW_TRUE,
    KW_VOID,
    KW_WHILE,

    // Operators
    PLUS,           // +
    MINUS,          // -
    STAR,           // *
    SLASH,          // /
    PERCENT,        // %
    CARET,          // ^
    INCREMENT,      // ++
    DECREMENT,      // --
    ASSIGN,         // =
    EQUAL,          // ==
    NOT_EQUAL,      // !=
    LESS,           // <
    LESS_EQUAL,     // <=
    GREATER,        // >
    GREATER_EQUAL,  // >=
    LOGICAL_AND,    // &&
    LOGICAL_OR,     // ||
    LOGICAL_NOT,    // !

    // Delimiters
    LBRACE,         // {
    RBRACE,         // }
    LPAREN,         // (
    RPAREN,         // )
    LBRACKET,       // [
    RBRACKET,       // ]
    SEMICOLON,      // ;
    COMMA,          // ,
    COLON           // :
};

const char* tokenTypeToString(TokenType type);

struct Token {
    TokenType type{TokenType::INVALID};
    std::string lexeme;
    SourceLocation location;
    size_t tokenIndex{0};

    Token() = default;
    Token(TokenType t, std::string lex, SourceLocation loc, size_t idx = 0)
        : type(t), lexeme(std::move(lex)), location(std::move(loc)), tokenIndex(idx) {}

    bool isTrivia() const {
        return type == TokenType::WHITESPACE ||
               type == TokenType::COMMENT_SINGLE ||
               type == TokenType::COMMENT_BLOCK;
    }

    bool isKeyword() const {
        return type >= TokenType::KW_ARRAY && type <= TokenType::KW_WHILE;
    }

    bool isTypeKeyword() const {
        return type == TokenType::KW_INTEGER ||
               type == TokenType::KW_BOOLEAN ||
               type == TokenType::KW_CHAR    ||
               type == TokenType::KW_STRING  ||
               type == TokenType::KW_VOID    ||
               type == TokenType::KW_AUTO;
    }

    bool isLiteral() const {
        return type == TokenType::INT_LITERAL  ||
               type == TokenType::BOOL_LITERAL ||
               type == TokenType::CHAR_LITERAL ||
               type == TokenType::STRING_LITERAL;
    }

    bool isOperator() const {
        return type >= TokenType::PLUS && type <= TokenType::LOGICAL_NOT;
    }

    bool isDelimiter() const {
        return type >= TokenType::LBRACE && type <= TokenType::COLON;
    }

    std::string toString() const;
};

} // namespace bminor

#endif // BMINOR_TOKEN_HPP
