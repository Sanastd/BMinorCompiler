#include "common/Diagnostics.hpp"
#include <algorithm>
#include <cstdio>
#include <sstream>

namespace bminor {

const char* diagnosticLevelToString(DiagnosticLevel level) {
    switch (level) {
        case DiagnosticLevel::Note:    return "note";
        case DiagnosticLevel::Info:    return "info";
        case DiagnosticLevel::Warning: return "warning";
        case DiagnosticLevel::Error:   return "error";
    }
    return "unknown";
}

const char* diagnosticPhaseToString(DiagnosticPhase phase) {
    switch (phase) {
        case DiagnosticPhase::Lexer:    return "lexer";
        case DiagnosticPhase::Parser:   return "parser";
        case DiagnosticPhase::Semantic: return "semantic";
    }
    return "unknown";
}

std::string escapeJsonString(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
                break;
        }
    }
    return out;
}

void DiagnosticEngine::report(DiagnosticLevel level, SourceLocation loc, const std::string& message,
                              size_t length, DiagnosticPhase phase) {
    switch (level) {
        case DiagnosticLevel::Error:   ++m_errorCount;   break;
        case DiagnosticLevel::Warning: ++m_warningCount; break;
        case DiagnosticLevel::Info:    ++m_infoCount;    break;
        case DiagnosticLevel::Note:    ++m_noteCount;    break;
    }
    m_diagnostics.emplace_back(level, std::move(loc), message, length, phase);
}

void DiagnosticEngine::error(SourceLocation loc, const std::string& message,
                             size_t length, DiagnosticPhase phase) {
    report(DiagnosticLevel::Error, std::move(loc), message, length, phase);
}

void DiagnosticEngine::warning(SourceLocation loc, const std::string& message,
                               size_t length, DiagnosticPhase phase) {
    report(DiagnosticLevel::Warning, std::move(loc), message, length, phase);
}

void DiagnosticEngine::info(SourceLocation loc, const std::string& message,
                            size_t length, DiagnosticPhase phase) {
    report(DiagnosticLevel::Info, std::move(loc), message, length, phase);
}

void DiagnosticEngine::note(SourceLocation loc, const std::string& message,
                            size_t length, DiagnosticPhase phase) {
    report(DiagnosticLevel::Note, std::move(loc), message, length, phase);
}

void DiagnosticEngine::clear() {
    m_diagnostics.clear();
    m_errorCount = 0;
    m_warningCount = 0;
    m_infoCount = 0;
    m_noteCount = 0;
}

std::string DiagnosticEngine::extractLine(const std::string& sourceCode, size_t lineNumber) const {
    if (sourceCode.empty() || lineNumber == 0) return "";
    size_t currentLine = 1;
    size_t startPos = 0;
    for (size_t i = 0; i < sourceCode.size(); ++i) {
        if (currentLine == lineNumber) {
            startPos = i;
            while (i < sourceCode.size() && sourceCode[i] != '\n' && sourceCode[i] != '\r') {
                ++i;
            }
            return sourceCode.substr(startPos, i - startPos);
        }
        if (sourceCode[i] == '\n') {
            ++currentLine;
        } else if (sourceCode[i] == '\r') {
            if (i + 1 < sourceCode.size() && sourceCode[i + 1] == '\n') {
                ++i;
            }
            ++currentLine;
        }
    }
    return "";
}

void DiagnosticEngine::printAll(std::ostream& os, const std::string& sourceCode) const {
    for (const auto& diag : m_diagnostics) {
        // Location
        os << "\033[1m" << diag.location.toString() << ": ";

        // Level + Phase
        switch (diag.level) {
            case DiagnosticLevel::Error:
                os << "\033[1;31merror\033[0m";
                break;
            case DiagnosticLevel::Warning:
                os << "\033[1;35mwarning\033[0m";
                break;
            case DiagnosticLevel::Info:
                os << "\033[1;34minfo\033[0m";
                break;
            case DiagnosticLevel::Note:
                os << "\033[1;36mnote\033[0m";
                break;
        }
        os << " [" << diagnosticPhaseToString(diag.phase) << "]: ";

        // Message
        os << "\033[1m" << diag.message << "\033[0m\n";

        // Source snippet with caret and squiggle underline matching length
        if (!sourceCode.empty() && diag.location.line > 0) {
            std::string lineStr = extractLine(sourceCode, diag.location.line);
            if (!lineStr.empty()) {
                os << "    " << lineStr << "\n";
                os << "    ";
                for (size_t c = 1; c < diag.location.column; ++c) {
                    if (c - 1 < lineStr.size() && lineStr[c - 1] == '\t') {
                        os << '\t';
                    } else {
                        os << ' ';
                    }
                }
                size_t maxRenderLen = 1;
                if (diag.location.column <= lineStr.size()) {
                    maxRenderLen = lineStr.size() - diag.location.column + 1;
                }
                size_t renderLen = std::max<size_t>(1, std::min(diag.length, maxRenderLen));

                os << "\033[1;32m^";
                for (size_t i = 1; i < renderLen; ++i) {
                    os << '~';
                }
                os << "\033[0m\n";
            }
        }
    }
}

void DiagnosticEngine::printJson(std::ostream& os) const {
    os << "[\n";
    for (size_t i = 0; i < m_diagnostics.size(); ++i) {
        const auto& diag = m_diagnostics[i];
        os << "  {\n"
           << "    \"severity\": \"" << diagnosticLevelToString(diag.level) << "\",\n"
           << "    \"phase\": \"" << diagnosticPhaseToString(diag.phase) << "\",\n"
           << "    \"message\": \"" << escapeJsonString(diag.message) << "\",\n"
           << "    \"file\": \"" << escapeJsonString(diag.location.filename) << "\",\n"
           << "    \"line\": " << diag.location.line << ",\n"
           << "    \"column\": " << diag.location.column << ",\n"
           << "    \"length\": " << diag.length << "\n"
           << "  }";
        if (i + 1 < m_diagnostics.size()) {
            os << ",";
        }
        os << "\n";
    }
    os << "]\n";
}

std::string DiagnosticEngine::toJson() const {
    std::ostringstream oss;
    printJson(oss);
    return oss.str();
}

} // namespace bminor
