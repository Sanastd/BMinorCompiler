#ifndef BMINOR_LEXER_HPP
#define BMINOR_LEXER_HPP

#include "lexer/Token.hpp"
#include "common/Diagnostics.hpp"
#include <string>
#include <vector>
#include <string_view>
#include <unordered_map>

namespace bminor {

class Lexer {
public:
    Lexer(std::string source, std::string filename, DiagnosticEngine& diagnostics);

    /// Tokenizes the entire source, returning all tokens including whitespace and comments (trivia)
    std::vector<Token> tokenize();

    /// Tokenizes and returns only non-trivia tokens (skips whitespace and comments)
    std::vector<Token> tokenizeFiltered();

    /// Utility functions for literal unescaping
    static std::string unescapeString(std::string_view raw);
    static char unescapeChar(std::string_view raw);

private:
    std::string m_source;
    std::string m_filename;
    DiagnosticEngine& m_diag;

    size_t m_cursor{0};
    size_t m_line{1};
    size_t m_column{1};
    size_t m_tokenIndex{0};

    char peek(size_t offset = 0) const;
    char advance();
    bool isAtEnd() const;
    bool match(char expected);

    SourceLocation currentLocation() const;

    Token scanNextToken();
    Token scanWhitespace();
    Token scanIdentifierOrKeyword();
    Token scanNumber();
    Token scanString();
    Token scanChar();
    Token scanSlashOrComment();

    static const std::unordered_map<std::string_view, TokenType>& getKeywords();
};

} // namespace bminor

#endif // BMINOR_LEXER_HPP
