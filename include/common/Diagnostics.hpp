#ifndef BMINOR_DIAGNOSTICS_HPP
#define BMINOR_DIAGNOSTICS_HPP

#include "common/SourceLocation.hpp"
#include <string>
#include <vector>
#include <iostream>

namespace bminor {

enum class DiagnosticLevel {
    Note,
    Warning,
    Error
};

struct Diagnostic {
    DiagnosticLevel level;
    SourceLocation location;
    std::string message;

    Diagnostic(DiagnosticLevel lvl, SourceLocation loc, std::string msg)
        : level(lvl), location(std::move(loc)), message(std::move(msg)) {}
};

class DiagnosticEngine {
public:
    DiagnosticEngine() = default;

    void report(DiagnosticLevel level, SourceLocation loc, const std::string& message);
    void error(SourceLocation loc, const std::string& message);
    void warning(SourceLocation loc, const std::string& message);
    void note(SourceLocation loc, const std::string& message);

    bool hasErrors() const { return m_errorCount > 0; }
    size_t errorCount() const { return m_errorCount; }
    size_t warningCount() const { return m_warningCount; }
    const std::vector<Diagnostic>& getDiagnostics() const { return m_diagnostics; }

    void printAll(std::ostream& os, const std::string& sourceCode = "") const;
    void clear();

private:
    std::vector<Diagnostic> m_diagnostics;
    size_t m_errorCount{0};
    size_t m_warningCount{0};

    std::string extractLine(const std::string& sourceCode, size_t lineNumber) const;
};

} // namespace bminor

#endif // BMINOR_DIAGNOSTICS_HPP
