#include "highlighter/HTMLRenderer.hpp"
#include <sstream>

namespace bminor {

const char* HTMLRenderer::getCssClass(HighlightKind kind) {
    switch (kind) {
        case HighlightKind::Keyword:            return "kw";
        case HighlightKind::TypeName:           return "type";
        case HighlightKind::VariableIdentifier: return "var";
        case HighlightKind::FunctionName:       return "fn";
        case HighlightKind::IntegerLiteral:     return "num";
        case HighlightKind::BooleanLiteral:     return "bool";
        case HighlightKind::StringCharLiteral:  return "str";
        case HighlightKind::Operator:           return "op";
        case HighlightKind::Delimiter:          return "delim";
        case HighlightKind::Comment:            return "comment";
        case HighlightKind::Error:              return "err";
        case HighlightKind::Whitespace:
        case HighlightKind::Default:
        default:
            return nullptr;
    }
}

std::string HTMLRenderer::escapeHtml(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&':  result += "&amp;"; break;
            case '<':  result += "&lt;"; break;
            case '>':  result += "&gt;"; break;
            case '"':  result += "&quot;"; break;
            case '\'': result += "&#39;"; break;
            default:   result += c; break;
        }
    }
    return result;
}

std::string HTMLRenderer::getStylesheet() {
    return R"(
    :root {
      --bg-color: #1e1e2e;
      --card-bg: #181825;
      --text-color: #cdd6f4;
      --kw-color: #89b4fa;       /* Bold Blue */
      --type-color: #94e2d5;     /* Teal / Cyan */
      --fn-color: #f9e2af;       /* Yellow / Gold */
      --var-color: #cdd6f4;      /* White / Default */
      --num-color: #fab387;      /* Orange */
      --bool-color: #fab387;     /* Orange */
      --str-color: #a6e3a1;      /* Warm Green */
      --op-color: #bac2de;       /* Light Gray */
      --delim-color: #9399b2;    /* Delimiters */
      --comment-color: #6c7086;  /* Dim Gray Italic */
      --err-color: #f38ba8;      /* Red Underline */
    }

    * { box-sizing: border-box; }

    body {
      background-color: var(--bg-color);
      color: var(--text-color);
      font-family: 'JetBrains Mono', 'Fira Code', 'Menlo', 'Consolas', monospace;
      margin: 0;
      padding: 24px;
      line-height: 1.6;
    }

    .container {
      max-width: 1000px;
      margin: 0 auto;
    }

    header {
      margin-bottom: 16px;
      padding-bottom: 12px;
      border-bottom: 1px solid #313244;
      display: flex;
      justify-content: space-between;
      align-items: center;
    }

    h1 {
      font-size: 1.25rem;
      margin: 0;
      color: #cdd6f4;
      font-weight: 600;
    }

    .badge {
      font-size: 0.75rem;
      padding: 4px 10px;
      border-radius: 9999px;
      background-color: #313244;
      color: #a6adc8;
    }

    pre {
      background-color: var(--card-bg);
      border: 1px solid #313244;
      border-radius: 8px;
      padding: 20px;
      overflow-x: auto;
      font-size: 14px;
      margin: 0;
      box-shadow: 0 4px 12px rgba(0, 0, 0, 0.4);
    }

    code {
      font-family: inherit;
      white-space: pre;
    }

    /* Semantic Syntax Classes */
    .kw { color: var(--kw-color); font-weight: bold; }
    .type { color: var(--type-color); }
    .fn { color: var(--fn-color); font-weight: 500; }
    .var { color: var(--var-color); }
    .num { color: var(--num-color); }
    .bool { color: var(--bool-color); font-weight: 600; }
    .str { color: var(--str-color); }
    .op { color: var(--op-color); }
    .delim { color: var(--delim-color); }
    .comment { color: var(--comment-color); font-style: italic; }
    .err { color: var(--err-color); text-decoration: underline wavy var(--err-color); font-weight: bold; }
)";
}

std::string HTMLRenderer::render(const std::vector<HighlightedSpan>& spans, const std::string& title) const {
    std::ostringstream oss;
    render(spans, oss, title);
    return oss.str();
}

void HTMLRenderer::render(const std::vector<HighlightedSpan>& spans, std::ostream& out, const std::string& title) const {
    out << "<!DOCTYPE html>\n"
        << "<html lang=\"en\">\n"
        << "<head>\n"
        << "  <meta charset=\"UTF-8\">\n"
        << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        << "  <title>" << escapeHtml(title) << " - B-Minor Syntax Highlighter</title>\n"
        << "  <style>" << getStylesheet() << "  </style>\n"
        << "</head>\n"
        << "<body>\n"
        << "  <div class=\"container\">\n"
        << "    <header>\n"
        << "      <h1>" << escapeHtml(title) << "</h1>\n"
        << "      <span class=\"badge\">B-Minor Language</span>\n"
        << "    </header>\n"
        << "    <pre><code>";

    for (const auto& span : spans) {
        std::string escaped = escapeHtml(span.text);
        const char* cssClass = getCssClass(span.kind);
        if (cssClass) {
            out << "<span class=\"" << cssClass << "\">" << escaped << "</span>";
        } else {
            out << escaped;
        }
    }

    out << "</code></pre>\n"
        << "  </div>\n"
        << "</body>\n"
        << "</html>\n";
}

} // namespace bminor
