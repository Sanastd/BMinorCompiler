#include "highlighter/ANSIRenderer.hpp"
#include <sstream>

namespace bminor {

const char* ANSIRenderer::getAnsiCode(HighlightKind kind) {
    switch (kind) {
        case HighlightKind::Keyword:
            return "\033[1;34m";        // Bold Blue
        case HighlightKind::TypeName:
            return "\033[36m";          // Teal / Cyan
        case HighlightKind::VariableIdentifier:
            return "\033[37m";          // White / Default
        case HighlightKind::FunctionName:
            return "\033[1;33m";        // Yellow / Gold
        case HighlightKind::IntegerLiteral:
            return "\033[38;5;208m";    // Orange (256-color)
        case HighlightKind::BooleanLiteral:
            return "\033[38;5;208m";    // Orange (256-color)
        case HighlightKind::StringCharLiteral:
            return "\033[32m";          // Warm Green
        case HighlightKind::Operator:
            return "\033[37m";          // Light Gray
        case HighlightKind::Delimiter:
            return "\033[90m";          // Gray / Delimiter
        case HighlightKind::Comment:
            return "\033[3;90m";        // Dim Gray, Italic
        case HighlightKind::Error:
            return "\033[4;31m";        // Red Underline
        case HighlightKind::Whitespace:
        case HighlightKind::Default:
        default:
            return "";
    }
}

std::string ANSIRenderer::render(const std::vector<HighlightedSpan>& spans) const {
    std::ostringstream oss;
    render(spans, oss);
    return oss.str();
}

void ANSIRenderer::render(const std::vector<HighlightedSpan>& spans, std::ostream& out) const {
    for (const auto& span : spans) {
        if (span.kind == HighlightKind::Whitespace) {
            out << span.text;
            continue;
        }

        const char* code = getAnsiCode(span.kind);
        if (code && *code) {
            out << code << span.text << "\033[0m";
        } else {
            out << span.text;
        }
    }
}

} // namespace bminor
