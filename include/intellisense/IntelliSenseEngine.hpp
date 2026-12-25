#ifndef BMINOR_INTELLISENSE_ENGINE_HPP
#define BMINOR_INTELLISENSE_ENGINE_HPP

#include "ast/AST.hpp"
#include "common/SourceLocation.hpp"
#include "lexer/Token.hpp"
#include "semantic/SymbolTable.hpp"
#include "semantic/TypeInfo.hpp"
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bminor {

struct CompletionItem {
    std::string label;
    std::string kind;   // "Variable", "Function", "Parameter", "Type", "Keyword"
    std::string detail; // e.g., "integer" or "(a: integer, b: integer) -> integer"
    bool expectedTypeMatch{false};
    int score{0};
};

struct HoverInfo {
    bool found{false};
    std::string name;
    std::string kind; // "Variable", "Function", "Parameter"
    std::string typeString;
    std::optional<std::string> signature;
    SourceLocation definitionLoc;
    size_t referenceCount{0};
    std::string scopeName;
};

class IntelliSenseEngine {
public:
    IntelliSenseEngine(const std::string& sourceCode,
                       const std::string& filename,
                       const std::vector<Token>& allTokens,
                       const Program* ast,
                       const SymbolTable& symbolTable);

    /// Context-aware code completion at 1-indexed (line, column).
    std::vector<CompletionItem> complete(size_t line, size_t column) const;

    /// Scope-exact hover information at 1-indexed (line, column).
    HoverInfo hover(size_t line, size_t column) const;

    /// Output formatters (human-readable or JSON)
    static void printCompletions(const std::vector<CompletionItem>& items,
                                 std::ostream& out, bool asJson = false);
    static void printHover(const HoverInfo& info,
                           std::ostream& out, bool asJson = false);

private:
    const std::string& m_sourceCode;
    std::string m_filename;
    const std::vector<Token>& m_allTokens;
    const Program* m_ast{nullptr};
    const SymbolTable& m_symbolTable;

    struct CallContext {
        bool inCall{false};
        std::string calleeName;
        size_t argIndex{0};
        std::shared_ptr<TypeInfo> expectedType;
    };

    std::string extractLine(size_t lineNumber) const;
    void extractPrefix(size_t line, size_t column, std::string& prefix, size_t& prefixStartCol) const;
    bool isInsideCommentOrString(size_t line, size_t column) const;
    std::vector<const Token*> collectTokensBefore(size_t line, size_t column) const;
    bool isTypeContext(const std::vector<const Token*>& prevTokens) const;
    CallContext detectCallContext(const std::vector<const Token*>& prevTokens, const Scope* activeScope) const;

    static int computeMatchScore(const std::string& candidate, const std::string& prefix);
    static HoverInfo buildHoverFromSymbol(const Symbol* sym);
};

} // namespace bminor

#endif // BMINOR_INTELLISENSE_ENGINE_HPP