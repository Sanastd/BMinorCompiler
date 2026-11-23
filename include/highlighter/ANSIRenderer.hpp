#ifndef BMINOR_ANSI_RENDERER_HPP
#define BMINOR_ANSI_RENDERER_HPP

#include "highlighter/SyntaxHighlighter.hpp"
#include <string>
#include <vector>
#include <iostream>

namespace bminor {

class ANSIRenderer {
public:
    ANSIRenderer() = default;

    /// Renders the highlighted spans to a string with ANSI escape codes
    std::string render(const std::vector<HighlightedSpan>& spans) const;

    /// Renders the highlighted spans directly to an output stream
    void render(const std::vector<HighlightedSpan>& spans, std::ostream& out) const;

private:
    static const char* getAnsiCode(HighlightKind kind);
};

} // namespace bminor

#endif // BMINOR_ANSI_RENDERER_HPP
