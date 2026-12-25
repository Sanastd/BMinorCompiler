#ifndef BMINOR_SYMBOL_TABLE_HPP
#define BMINOR_SYMBOL_TABLE_HPP

#include "common/SourceLocation.hpp"
#include "semantic/TypeInfo.hpp"
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace bminor {

class Scope;

enum class SymbolKind {
    Variable,
    Function,
    Parameter
};

const char* symbolKindToString(SymbolKind kind);

struct FunctionSignature {
    std::shared_ptr<TypeInfo> returnType;
    std::vector<std::pair<std::string, std::shared_ptr<TypeInfo>>> params;

    std::string toString() const;
};

struct Symbol {
    std::string name;
    SymbolKind kind{SymbolKind::Variable};
    std::shared_ptr<TypeInfo> type;
    Scope* scope{nullptr};
    SourceLocation definitionLoc;
    size_t definitionLength{1};
    std::vector<SourceLocation> references;
    std::optional<FunctionSignature> signature;
    bool isInitialized{false};
    bool isUsed{false};
    bool isPrototype{false};
    bool isDefined{false};
    size_t declOrder{0};

    Symbol() = default;
    Symbol(std::string n, SymbolKind k, std::shared_ptr<TypeInfo> t,
           SourceLocation loc, size_t len, size_t order = 0)
        : name(std::move(n)),
          kind(k),
          type(std::move(t)),
          definitionLoc(std::move(loc)),
          definitionLength(len > 0 ? len : 1),
          declOrder(order) {}
};

enum class ScopeKind {
    Global,
    Function,
    Block
};

const char* scopeKindToString(ScopeKind kind);

class Scope {
public:
    ScopeKind kind{ScopeKind::Block};
    std::string name;
    Scope* parent{nullptr};
    std::vector<std::unique_ptr<Scope>> children;
    SourceSpan span;
    std::unordered_map<std::string, std::unique_ptr<Symbol>> symbols;
    std::vector<Symbol*> orderedSymbols;

    Scope(ScopeKind k, std::string n, Scope* p, SourceSpan sp)
        : kind(k), name(std::move(n)), parent(p), span(std::move(sp)) {}

    Symbol* define(std::unique_ptr<Symbol> symbol);

    Symbol* lookupLocal(const std::string& symName) const;

    Symbol* lookup(const std::string& symName) const;

    Symbol* lookupOuter(const std::string& symName) const;

    Scope* addChild(ScopeKind childKind, std::string childName, SourceSpan childSpan);

    std::vector<Symbol*> collectVisibleSymbols(const SourceLocation& cursorLoc) const;

    std::vector<std::pair<Symbol*, int>> collectVisibleSymbolsWithDepth(const SourceLocation& cursorLoc) const;
};

class SymbolTable {
public:
    SymbolTable();

    Scope* globalScope() const { return m_globalScope.get(); }
    Scope* currentScope() const { return m_currentScope; }

    Scope* enterScope(ScopeKind kind, const std::string& name, SourceSpan span);
    void exitScope();

    size_t nextDeclOrder() { return m_nextDeclOrder++; }

    const Scope* findScopeAt(size_t line, size_t column) const;
    Scope* findScopeAt(size_t line, size_t column);

    void print(std::ostream& out) const;

private:
    std::unique_ptr<Scope> m_globalScope;
    Scope* m_currentScope{nullptr};
    size_t m_nextDeclOrder{1};

    static const Scope* findScopeRecursive(const Scope* scope, size_t line, size_t column);
    static void printScopeRecursive(const Scope* scope, std::ostream& out, int indent);
};

}

#endif
