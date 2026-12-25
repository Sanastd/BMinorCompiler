#include "semantic/SymbolTable.hpp"
#include <limits>
#include <sstream>
#include <unordered_set>

namespace bminor {

const char* symbolKindToString(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::Variable:  return "Variable";
        case SymbolKind::Function:  return "Function";
        case SymbolKind::Parameter: return "Parameter";
    }
    return "Unknown";
}

const char* scopeKindToString(ScopeKind kind) {
    switch (kind) {
        case ScopeKind::Global:   return "Global";
        case ScopeKind::Function: return "Function";
        case ScopeKind::Block:    return "Block";
    }
    return "Unknown";
}

std::string FunctionSignature::toString() const {
    std::ostringstream oss;
    oss << "(";
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) oss << ", ";
        if (!params[i].first.empty()) {
            oss << params[i].first << ": ";
        }
        oss << (params[i].second ? params[i].second->toString() : "<unknown>");
    }
    oss << ") -> " << (returnType ? returnType->toString() : "<unknown>");
    return oss.str();
}

Symbol* Scope::define(std::unique_ptr<Symbol> symbol) {
    if (!symbol) return nullptr;
    if (symbols.find(symbol->name) != symbols.end()) {
        return nullptr;
    }
    symbol->scope = this;
    Symbol* rawPtr = symbol.get();
    orderedSymbols.push_back(rawPtr);
    symbols.emplace(symbol->name, std::move(symbol));
    return rawPtr;
}

Symbol* Scope::lookupLocal(const std::string& symName) const {
    auto it = symbols.find(symName);
    if (it != symbols.end()) {
        return it->second.get();
    }
    return nullptr;
}

Symbol* Scope::lookup(const std::string& symName) const {
    for (const Scope* cur = this; cur != nullptr; cur = cur->parent) {
        if (Symbol* found = cur->lookupLocal(symName)) {
            return found;
        }
    }
    return nullptr;
}

Symbol* Scope::lookupOuter(const std::string& symName) const {
    if (!parent) return nullptr;
    return parent->lookup(symName);
}

Scope* Scope::addChild(ScopeKind childKind, std::string childName, SourceSpan childSpan) {
    auto child = std::make_unique<Scope>(childKind, std::move(childName), this, std::move(childSpan));
    Scope* rawPtr = child.get();
    children.push_back(std::move(child));
    return rawPtr;
}

std::vector<Symbol*> Scope::collectVisibleSymbols(const SourceLocation& cursorLoc) const {
    auto withDepth = collectVisibleSymbolsWithDepth(cursorLoc);
    std::vector<Symbol*> result;
    result.reserve(withDepth.size());
    for (const auto& entry : withDepth) {
        result.push_back(entry.first);
    }
    return result;
}

std::vector<std::pair<Symbol*, int>> Scope::collectVisibleSymbolsWithDepth(const SourceLocation& cursorLoc) const {
    std::vector<std::pair<Symbol*, int>> result;
    std::unordered_set<std::string> seen;

    int depth = 0;
    for (const Scope* cur = this; cur != nullptr; cur = cur->parent, ++depth) {
        for (Symbol* sym : cur->orderedSymbols) {
            if (!sym) continue;
            if (seen.find(sym->name) != seen.end()) {
                continue; // Shadowed by an inner scope
            }

            // Enforce declaration-before-use for local variables
            if (cur->kind != ScopeKind::Global && sym->kind == SymbolKind::Variable) {
                if (sym->definitionLoc.isAfterOrAt(cursorLoc.line, cursorLoc.column)) {
                    continue;
                }
            }

            seen.insert(sym->name);
            result.emplace_back(sym, depth);
        }
    }

    return result;
}

SymbolTable::SymbolTable() {
    SourceLocation start("", 1, 1, 0);
    SourceLocation end("", std::numeric_limits<size_t>::max(), std::numeric_limits<size_t>::max(),
                       std::numeric_limits<size_t>::max());
    m_globalScope = std::make_unique<Scope>(ScopeKind::Global, "Global", nullptr, SourceSpan(start, end));
    m_currentScope = m_globalScope.get();
}

Scope* SymbolTable::enterScope(ScopeKind kind, const std::string& name, SourceSpan span) {
    m_currentScope = m_currentScope->addChild(kind, name, std::move(span));
    return m_currentScope;
}

void SymbolTable::exitScope() {
    if (m_currentScope && m_currentScope->parent) {
        m_currentScope = m_currentScope->parent;
    }
}

const Scope* SymbolTable::findScopeRecursive(const Scope* scope, size_t line, size_t column) {
    if (!scope || !scope->span.contains(line, column)) {
        return nullptr;
    }

    for (const auto& child : scope->children) {
        if (const Scope* deeper = findScopeRecursive(child.get(), line, column)) {
            return deeper;
        }
    }

    return scope;
}

const Scope* SymbolTable::findScopeAt(size_t line, size_t column) const {
    const Scope* found = findScopeRecursive(m_globalScope.get(), line, column);
    return found ? found : m_globalScope.get();
}

Scope* SymbolTable::findScopeAt(size_t line, size_t column) {
    return const_cast<Scope*>(static_cast<const SymbolTable*>(this)->findScopeAt(line, column));
}

void SymbolTable::printScopeRecursive(const Scope* scope, std::ostream& out, int indent) {
    if (!scope) return;
    auto printIndent = [&](int level) {
        for (int i = 0; i < level; ++i) out << "  ";
    };

    printIndent(indent);
    out << "Scope [" << scopeKindToString(scope->kind) << "] " << scope->name;
    if (scope->kind != ScopeKind::Global && scope->span.isValid()) {
        out << " (" << scope->span.start.line << ":" << scope->span.start.column
            << " - " << scope->span.end.line << ":" << scope->span.end.column << ")";
    }
    out << "\n";

    if (scope->orderedSymbols.empty()) {
        printIndent(indent + 1);
        out << "(no symbols)\n";
    } else {
        for (const Symbol* sym : scope->orderedSymbols) {
            printIndent(indent + 1);
            out << "- " << sym->name
                << " [" << symbolKindToString(sym->kind) << "] : ";
            if (sym->signature.has_value()) {
                out << sym->signature->toString();
            } else if (sym->type) {
                out << sym->type->toString();
            } else {
                out << "<unknown>";
            }
            out << " | def@" << sym->definitionLoc.toString()
                << " | init=" << (sym->isInitialized ? "yes" : "no")
                << " | used=" << (sym->isUsed ? "yes" : "no");
            if (sym->kind == SymbolKind::Function) {
                out << " | " << (sym->isDefined ? "defined" : "prototype");
            }
            out << " | refs=" << sym->references.size();
            if (!sym->references.empty()) {
                out << " [";
                for (size_t i = 0; i < sym->references.size(); ++i) {
                    if (i > 0) out << ", ";
                    out << sym->references[i].line << ":" << sym->references[i].column;
                }
                out << "]";
            }
            out << "\n";
        }
    }

    for (const auto& child : scope->children) {
        printScopeRecursive(child.get(), out, indent + 1);
    }
}

void SymbolTable::print(std::ostream& out) const {
    printScopeRecursive(m_globalScope.get(), out, 0);
}

} // namespace bminor