#ifndef BMINOR_DIAGNOSTICS_HPP
#define BMINOR_DIAGNOSTICS_HPP

#include "common/SourceLocation.hpp"
#include <string>
#include <vector>
#include <iostream>

namespace bminor {

enum class DiagnosticLevel {
    Note,
    Info,
    Warning,
    Error
};

enum class DiagnosticPhase {
    Lexer,
    Parser,
    Semantic
};

const char* diagnosticLevelToString(DiagnosticLevel level);
const char* diagnosticPhaseToString(DiagnosticPhase phase);

/// Utility to escape strings for valid JSON emission
std::string escapeJsonString(const std::string& input);

struct Diagnostic {
    DiagnosticLevel level;
    DiagnosticPhase phase;
    SourceLocation location;
    size_t length{1};
    std::string message;

    Diagnostic(DiagnosticLevel lvl, SourceLocation loc, std::string msg,
               size_t len = 1, DiagnosticPhase ph = DiagnosticPhase::Semantic)
        : level(lvl),
          phase(ph),
          location(std::move(loc)),
          length(len > 0 ? len : 1),
          message(std::move(msg)) {}
};

class DiagnosticEngine {
public:
    DiagnosticEngine() = default;

    void report(DiagnosticLevel level, SourceLocation loc, const std::string& message,
                size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Semantic);
    void error(SourceLocation loc, const std::string& message,
               size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Semantic);
    void warning(SourceLocation loc, const std::string& message,
                 size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Semantic);
    void info(SourceLocation loc, const std::string& message,
              size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Semantic);
    void note(SourceLocation loc, const std::string& message,
              size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Semantic);

    bool hasErrors() const { return m_errorCount > 0; }
    bool hasDiagnostics() const { return !m_diagnostics.empty(); }
    size_t errorCount() const { return m_errorCount; }
    size_t warningCount() const { return m_warningCount; }
    size_t infoCount() const { return m_infoCount; }
    size_t noteCount() const { return m_noteCount; }
    const std::vector<Diagnostic>& getDiagnostics() const { return m_diagnostics; }

    void printAll(std::ostream& os, const std::string& sourceCode = "") const;
    void printJson(std::ostream& os) const;
    std::string toJson() const;
    void clear();

private:
    std::vector<Diagnostic> m_diagnostics;
    size_t m_errorCount{0};
    size_t m_warningCount{0};
    size_t m_infoCount{0};
    size_t m_noteCount{0};

    std::string extractLine(const std::string& sourceCode, size_t lineNumber) const;
};

} // namespace bminor

#endif // BMINOR_DIAGNOSTICS_HPP
