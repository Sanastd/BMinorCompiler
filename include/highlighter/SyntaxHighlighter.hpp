#ifndef BMINOR_SYNTAX_HIGHLIGHTER_HPP
#define BMINOR_SYNTAX_HIGHLIGHTER_HPP

#include "lexer/Token.hpp"
#include "ast/AST.hpp"
#include <string>
#include <vector>
#include <memory>

namespace bminor {

enum class HighlightKind {
    Keyword,            // Bold Blue
    TypeName,           // Teal / Cyan
    VariableIdentifier, // White / Default
    FunctionName,       // Yellow / Gold
    IntegerLiteral,     // Orange
    BooleanLiteral,     // Orange
    StringCharLiteral,  // Warm Green
    Operator,           // Light Gray
    Delimiter,          // Light Gray / Default
    Comment,            // Dim Gray Italic
    Error,              // Red Underline
    Whitespace,         // None (preserve layout)
    Default             // Normal
};

const char* highlightKindToString(HighlightKind kind);

struct HighlightedSpan {
    HighlightKind kind{HighlightKind::Default};
    std::string text;
    SourceLocation location;

    HighlightedSpan(HighlightKind k, std::string t, SourceLocation loc)
        : kind(k), text(std::move(t)), location(std::move(loc)) {}
};

class SyntaxHighlighter {
public:
    SyntaxHighlighter() = default;

    /// Classifies all tokens using AST context (distinguishing function names from variables)
    /// and preserves all trivia (comments, whitespace) and invalid tokens.
    std::vector<HighlightedSpan> highlight(const std::vector<Token>& allTokens,
                                           const Program* ast = nullptr);
};

} // namespace bminor

#endif // BMINOR_SYNTAX_HIGHLIGHTER_HPP
