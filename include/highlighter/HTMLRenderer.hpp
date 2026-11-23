#ifndef BMINOR_HTML_RENDERER_HPP
#define BMINOR_HTML_RENDERER_HPP

#include "highlighter/SyntaxHighlighter.hpp"
#include <string>
#include <vector>
#include <iostream>

namespace bminor {

class HTMLRenderer {
public:
    HTMLRenderer() = default;

    /// Renders the highlighted spans to a complete, standalone HTML5 document string
    std::string render(const std::vector<HighlightedSpan>& spans, const std::string& title = "B-Minor Source") const;

    /// Writes the standalone HTML document directly to an output stream
    void render(const std::vector<HighlightedSpan>& spans, std::ostream& out, const std::string& title = "B-Minor Source") const;

    /// Utility to escape HTML entities: &, <, >, "
    static std::string escapeHtml(const std::string& text);

private:
    static const char* getCssClass(HighlightKind kind);
    static std::string getStylesheet();
};

} // namespace bminor

#endif // BMINOR_HTML_RENDERER_HPP
