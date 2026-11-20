#include "lexer/Token.hpp"
#include <sstream>

namespace bminor {

const char* tokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::END_OF_FILE:    return "END_OF_FILE";
        case TokenType::INVALID:        return "INVALID";
        case TokenType::WHITESPACE:     return "WHITESPACE";
        case TokenType::COMMENT_SINGLE: return "COMMENT_SINGLE";
        case TokenType::COMMENT_BLOCK:  return "COMMENT_BLOCK";

        case TokenType::IDENTIFIER:     return "IDENTIFIER";
        case TokenType::INT_LITERAL:    return "INT_LITERAL";
        case TokenType::BOOL_LITERAL:   return "BOOL_LITERAL";
        case TokenType::CHAR_LITERAL:   return "CHAR_LITERAL";
        case TokenType::STRING_LITERAL: return "STRING_LITERAL";

        case TokenType::KW_ARRAY:       return "KW_ARRAY";
        case TokenType::KW_AUTO:        return "KW_AUTO";
        case TokenType::KW_BOOLEAN:     return "KW_BOOLEAN";
        case TokenType::KW_CHAR:        return "KW_CHAR";
        case TokenType::KW_ELSE:        return "KW_ELSE";
        case TokenType::KW_FALSE:       return "KW_FALSE";
        case TokenType::KW_FOR:         return "KW_FOR";
        case TokenType::KW_FUNCTION:    return "KW_FUNCTION";
        case TokenType::KW_IF:          return "KW_IF";
        case TokenType::KW_INTEGER:     return "KW_INTEGER";
        case TokenType::KW_PRINT:       return "KW_PRINT";
        case TokenType::KW_RETURN:      return "KW_RETURN";
        case TokenType::KW_STRING:      return "KW_STRING";
        case TokenType::KW_TRUE:        return "KW_TRUE";
        case TokenType::KW_VOID:        return "KW_VOID";
        case TokenType::KW_WHILE:       return "KW_WHILE";

        case TokenType::PLUS:           return "PLUS";
        case TokenType::MINUS:          return "MINUS";
        case TokenType::STAR:           return "STAR";
        case TokenType::SLASH:          return "SLASH";
        case TokenType::PERCENT:        return "PERCENT";
        case TokenType::CARET:          return "CARET";
        case TokenType::INCREMENT:      return "INCREMENT";
        case TokenType::DECREMENT:      return "DECREMENT";
        case TokenType::ASSIGN:         return "ASSIGN";
        case TokenType::EQUAL:          return "EQUAL";
        case TokenType::NOT_EQUAL:      return "NOT_EQUAL";
        case TokenType::LESS:           return "LESS";
        case TokenType::LESS_EQUAL:     return "LESS_EQUAL";
        case TokenType::GREATER:        return "GREATER";
        case TokenType::GREATER_EQUAL:  return "GREATER_EQUAL";
        case TokenType::LOGICAL_AND:    return "LOGICAL_AND";
        case TokenType::LOGICAL_OR:     return "LOGICAL_OR";
        case TokenType::LOGICAL_NOT:    return "LOGICAL_NOT";

        case TokenType::LBRACE:         return "LBRACE";
        case TokenType::RBRACE:         return "RBRACE";
        case TokenType::LPAREN:         return "LPAREN";
        case TokenType::RPAREN:         return "RPAREN";
        case TokenType::LBRACKET:       return "LBRACKET";
        case TokenType::RBRACKET:       return "RBRACKET";
        case TokenType::SEMICOLON:      return "SEMICOLON";
        case TokenType::COMMA:          return "COMMA";
        case TokenType::COLON:          return "COLON";
    }
    return "UNKNOWN";
}

std::string Token::toString() const {
    std::ostringstream oss;
    oss << "[" << location.toString() << "] "
        << tokenTypeToString(type) << " ('" << lexeme << "')";
    return oss.str();
}

} // namespace bminor
