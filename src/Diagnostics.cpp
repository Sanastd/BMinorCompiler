#include "common/Diagnostics.hpp"
#include <sstream>

namespace bminor {

void DiagnosticEngine::report(DiagnosticLevel level, SourceLocation loc, const std::string& message) {
    if (level == DiagnosticLevel::Error) {
        ++m_errorCount;
    } else if (level == DiagnosticLevel::Warning) {
        ++m_warningCount;
    }
    m_diagnostics.emplace_back(level, std::move(loc), message);
}

void DiagnosticEngine::error(SourceLocation loc, const std::string& message) {
    report(DiagnosticLevel::Error, std::move(loc), message);
}

void DiagnosticEngine::warning(SourceLocation loc, const std::string& message) {
    report(DiagnosticLevel::Warning, std::move(loc), message);
}

void DiagnosticEngine::note(SourceLocation loc, const std::string& message) {
    report(DiagnosticLevel::Note, std::move(loc), message);
}

void DiagnosticEngine::clear() {
    m_diagnostics.clear();
    m_errorCount = 0;
    m_warningCount = 0;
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

        // Level
        switch (diag.level) {
            case DiagnosticLevel::Error:
                os << "\033[1;31merror:\033[0m ";
                break;
            case DiagnosticLevel::Warning:
                os << "\033[1;35mwarning:\033[0m ";
                break;
            case DiagnosticLevel::Note:
                os << "\033[1;36mnote:\033[0m ";
                break;
        }

        // Message
        os << "\033[1m" << diag.message << "\033[0m\n";

        // Source snippet with caret indicator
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
                os << "\033[1;32m^\033[0m\n";
            }
        }
    }
}

} // namespace bminor
