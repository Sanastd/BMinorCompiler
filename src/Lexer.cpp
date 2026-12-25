#include "lexer/Lexer.hpp"
#include <cctype>
#include <sstream>

namespace bminor {

const std::unordered_map<std::string_view, TokenType>& Lexer::getKeywords() {
    static const std::unordered_map<std::string_view, TokenType> keywords = {
        {"array",    TokenType::KW_ARRAY},
        {"auto",     TokenType::KW_AUTO},
        {"boolean",  TokenType::KW_BOOLEAN},
        {"char",     TokenType::KW_CHAR},
        {"else",     TokenType::KW_ELSE},
        {"false",    TokenType::BOOL_LITERAL},
        {"for",      TokenType::KW_FOR},
        {"function", TokenType::KW_FUNCTION},
        {"if",       TokenType::KW_IF},
        {"integer",  TokenType::KW_INTEGER},
        {"print",    TokenType::KW_PRINT},
        {"return",   TokenType::KW_RETURN},
        {"string",   TokenType::KW_STRING},
        {"true",     TokenType::BOOL_LITERAL},
        {"void",     TokenType::KW_VOID},
        {"while",    TokenType::KW_WHILE}
    };
    return keywords;
}

Lexer::Lexer(std::string source, std::string filename, DiagnosticEngine& diagnostics)
    : m_source(std::move(source)), m_filename(std::move(filename)), m_diag(diagnostics) {}

char Lexer::peek(size_t offset) const {
    if (m_cursor + offset >= m_source.size()) {
        return '\0';
    }
    return m_source[m_cursor + offset];
}

char Lexer::advance() {
    if (isAtEnd()) return '\0';
    char c = m_source[m_cursor++];
    if (c == '\n') {
        ++m_line;
        m_column = 1;
    } else if (c == '\r') {
        if (peek() == '\n') {
            ++m_cursor; // consume '\n' of CRLF
        }
        ++m_line;
        m_column = 1;
    } else {
        ++m_column;
    }
    return c;
}

bool Lexer::isAtEnd() const {
    return m_cursor >= m_source.size();
}

bool Lexer::match(char expected) {
    if (isAtEnd() || m_source[m_cursor] != expected) return false;
    advance();
    return true;
}

SourceLocation Lexer::currentLocation() const {
    return SourceLocation(m_filename, m_line, m_column, m_cursor);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    m_cursor = 0;
    m_line = 1;
    m_column = 1;
    m_tokenIndex = 0;

    while (!isAtEnd()) {
        Token token = scanNextToken();
        token.tokenIndex = m_tokenIndex++;
        tokens.push_back(token);
    }

    tokens.emplace_back(TokenType::END_OF_FILE, "", currentLocation(), m_tokenIndex++);
    return tokens;
}

std::vector<Token> Lexer::tokenizeFiltered() {
    std::vector<Token> all = tokenize();
    std::vector<Token> filtered;
    for (auto& tok : all) {
        if (!tok.isTrivia()) {
            filtered.push_back(std::move(tok));
        }
    }
    return filtered;
}

Token Lexer::scanNextToken() {
    char c = peek();

    // 1. Whitespace
    if (std::isspace(static_cast<unsigned char>(c))) {
        return scanWhitespace();
    }

    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    // 2. Comments or Division
    if (c == '/') {
        if (peek(1) == '/' || peek(1) == '*') {
            return scanSlashOrComment();
        }
    }

    // 3. Identifiers & Keywords
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
        return scanIdentifierOrKeyword();
    }

    // 4. Numbers (Integer literals)
    if (std::isdigit(static_cast<unsigned char>(c))) {
        return scanNumber();
    }

    // 5. String Literals
    if (c == '"') {
        return scanString();
    }

    // 6. Character Literals
    if (c == '\'') {
        return scanChar();
    }

    // 7. Multi-character and single-character operators / delimiters
    advance(); // Consume the character
    switch (c) {
        // Operators with possible 2nd char (Maximal Munch)
        case '+':
            if (match('+')) {
                return Token(TokenType::INCREMENT, "++", startLoc);
            }
            return Token(TokenType::PLUS, "+", startLoc);

        case '-':
            if (match('-')) {
                return Token(TokenType::DECREMENT, "--", startLoc);
            }
            return Token(TokenType::MINUS, "-", startLoc);

        case '*':
            return Token(TokenType::STAR, "*", startLoc);

        case '/':
            return Token(TokenType::SLASH, "/", startLoc);

        case '%':
            return Token(TokenType::PERCENT, "%", startLoc);

        case '^':
            return Token(TokenType::CARET, "^", startLoc);

        case '=':
            if (match('=')) {
                return Token(TokenType::EQUAL, "==", startLoc);
            }
            return Token(TokenType::ASSIGN, "=", startLoc);

        case '!':
            if (match('=')) {
                return Token(TokenType::NOT_EQUAL, "!=", startLoc);
            }
            return Token(TokenType::LOGICAL_NOT, "!", startLoc);

        case '<':
            if (match('=')) {
                return Token(TokenType::LESS_EQUAL, "<=", startLoc);
            }
            return Token(TokenType::LESS, "<", startLoc);

        case '>':
            if (match('=')) {
                return Token(TokenType::GREATER_EQUAL, ">=", startLoc);
            }
            return Token(TokenType::GREATER, ">", startLoc);

        case '&':
            if (match('&')) {
                return Token(TokenType::LOGICAL_AND, "&&", startLoc);
            }
            m_diag.error(startLoc, "Unrecognized token '&'; did you mean '&&'?", 1, DiagnosticPhase::Lexer);
            return Token(TokenType::INVALID, "&", startLoc);

        case '|':
            if (match('|')) {
                return Token(TokenType::LOGICAL_OR, "||", startLoc);
            }
            m_diag.error(startLoc, "Unrecognized token '|'; did you mean '||'?", 1, DiagnosticPhase::Lexer);
            return Token(TokenType::INVALID, "|", startLoc);

        // Delimiters
        case '{': return Token(TokenType::LBRACE, "{", startLoc);
        case '}': return Token(TokenType::RBRACE, "}", startLoc);
        case '(': return Token(TokenType::LPAREN, "(", startLoc);
        case ')': return Token(TokenType::RPAREN, ")", startLoc);
        case '[': return Token(TokenType::LBRACKET, "[", startLoc);
        case ']': return Token(TokenType::RBRACKET, "]", startLoc);
        case ';': return Token(TokenType::SEMICOLON, ";", startLoc);
        case ',': return Token(TokenType::COMMA, ",", startLoc);
        case ':': return Token(TokenType::COLON, ":", startLoc);

        default:
            std::string badLexeme = m_source.substr(startOffset, m_cursor - startOffset);
            m_diag.error(startLoc, "Unrecognized character '" + badLexeme + "'",
                         badLexeme.size(), DiagnosticPhase::Lexer);
            return Token(TokenType::INVALID, badLexeme, startLoc);
    }
}

Token Lexer::scanWhitespace() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    while (!isAtEnd() && std::isspace(static_cast<unsigned char>(peek()))) {
        advance();
    }

    std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
    return Token(TokenType::WHITESPACE, std::move(lexeme), startLoc);
}

Token Lexer::scanIdentifierOrKeyword() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    while (!isAtEnd() && (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')) {
        advance();
    }

    std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);

    // Keyword lookup (Keyword-before-Identifier priority)
    const auto& keywords = getKeywords();
    auto it = keywords.find(lexeme);
    if (it != keywords.end()) {
        return Token(it->second, std::move(lexeme), startLoc);
    }

    return Token(TokenType::IDENTIFIER, std::move(lexeme), startLoc);
}

Token Lexer::scanNumber() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    while (!isAtEnd() && std::isdigit(static_cast<unsigned char>(peek()))) {
        advance();
    }

    std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
    return Token(TokenType::INT_LITERAL, std::move(lexeme), startLoc);
}

Token Lexer::scanString() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    advance(); // Consume opening '"'

    bool escaped = false;
    while (!isAtEnd()) {
        char c = peek();
        if (c == '\n' || c == '\r') {
            // Unterminated string literal before newline
            std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
            m_diag.error(startLoc, "Unterminated string literal", lexeme.size(), DiagnosticPhase::Lexer);
            return Token(TokenType::INVALID, std::move(lexeme), startLoc);
        }

        advance();
        if (escaped) {
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '"') {
            // Successfully reached closing quote
            std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
            return Token(TokenType::STRING_LITERAL, std::move(lexeme), startLoc);
        }
    }

    // Unterminated string literal at EOF
    std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
    m_diag.error(startLoc, "Unterminated string literal at end of file", lexeme.size(), DiagnosticPhase::Lexer);
    return Token(TokenType::INVALID, std::move(lexeme), startLoc);
}

Token Lexer::scanChar() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    advance(); // Consume opening '\''

    if (peek() == '\'') {
        advance(); // consume closing '\''
        m_diag.error(startLoc, "Empty character literal", 2, DiagnosticPhase::Lexer);
        return Token(TokenType::INVALID, "''", startLoc);
    }

    bool escaped = false;
    size_t charCount = 0;

    while (!isAtEnd()) {
        char c = peek();
        if (c == '\n' || c == '\r') {
            std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
            m_diag.error(startLoc, "Unterminated character literal", lexeme.size(), DiagnosticPhase::Lexer);
            return Token(TokenType::INVALID, std::move(lexeme), startLoc);
        }

        advance();
        if (escaped) {
            escaped = false;
            ++charCount;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '\'') {
            // Closing quote
            if (charCount > 1) {
                std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
                m_diag.error(startLoc, "Multi-character character literal", lexeme.size(), DiagnosticPhase::Lexer);
                return Token(TokenType::INVALID, std::move(lexeme), startLoc);
            }
            std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
            return Token(TokenType::CHAR_LITERAL, std::move(lexeme), startLoc);
        } else {
            ++charCount;
        }
    }

    std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
    m_diag.error(startLoc, "Unterminated character literal at end of file", lexeme.size(), DiagnosticPhase::Lexer);
    return Token(TokenType::INVALID, std::move(lexeme), startLoc);
}

Token Lexer::scanSlashOrComment() {
    SourceLocation startLoc = currentLocation();
    size_t startOffset = m_cursor;

    advance(); // consume first '/'

    if (peek() == '/') {
        // Single-line comment: // ...
        advance(); // consume second '/'
        while (!isAtEnd() && peek() != '\n' && peek() != '\r') {
            advance();
        }
        // Notice we do NOT consume the newline here; scanWhitespace() will handle newline
        std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
        return Token(TokenType::COMMENT_SINGLE, std::move(lexeme), startLoc);
    }

    if (peek() == '*') {
        // Multi-line block comment: /* ... */
        advance(); // consume '*'
        while (!isAtEnd()) {
            if (peek() == '*' && peek(1) == '/') {
                advance(); // consume '*'
                advance(); // consume '/'
                std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
                return Token(TokenType::COMMENT_BLOCK, std::move(lexeme), startLoc);
            }
            advance();
        }

        // Unterminated block comment
        std::string lexeme = m_source.substr(startOffset, m_cursor - startOffset);
        size_t firstLineLen = lexeme.find_first_of("\r\n");
        size_t errLen = (firstLineLen == std::string::npos) ? lexeme.size() : firstLineLen;
        m_diag.error(startLoc, "Unterminated block comment", errLen > 0 ? errLen : 2, DiagnosticPhase::Lexer);
        return Token(TokenType::INVALID, std::move(lexeme), startLoc);
    }

    // Solitary '/'
    return Token(TokenType::SLASH, "/", startLoc);
}

std::string Lexer::unescapeString(std::string_view raw) {
    if (raw.size() < 2 || raw.front() != '"' || raw.back() != '"') {
        return std::string(raw);
    }
    std::string result;
    result.reserve(raw.size() - 2);

    for (size_t i = 1; i + 1 < raw.size(); ++i) {
        if (raw[i] == '\\' && i + 2 < raw.size()) {
            ++i;
            switch (raw[i]) {
                case 'a':  result += '\a'; break;
                case 'b':  result += '\b'; break;
                case 'f':  result += '\f'; break;
                case 'n':  result += '\n'; break;
                case 'r':  result += '\r'; break;
                case 't':  result += '\t'; break;
                case 'v':  result += '\v'; break;
                case '\\': result += '\\'; break;
                case '\'': result += '\''; break;
                case '"':  result += '"';  break;
                case '0':  result += '\0'; break;
                default:   result += raw[i]; break;
            }
        } else {
            result += raw[i];
        }
    }
    return result;
}

char Lexer::unescapeChar(std::string_view raw) {
    if (raw.size() < 2 || raw.front() != '\'' || raw.back() != '\'') {
        return raw.empty() ? '\0' : raw[0];
    }
    if (raw.size() == 3) {
        return raw[1];
    }
    if (raw.size() == 4 && raw[1] == '\\') {
        switch (raw[2]) {
            case 'a':  return '\a';
            case 'b':  return '\b';
            case 'f':  return '\f';
            case 'n':  return '\n';
            case 'r':  return '\r';
            case 't':  return '\t';
            case 'v':  return '\v';
            case '\\': return '\\';
            case '\'': return '\'';
            case '"':  return '"';
            case '0':  return '\0';
            default:   return raw[2];
        }
    }
    return raw[1];
}

} // namespace bminor
