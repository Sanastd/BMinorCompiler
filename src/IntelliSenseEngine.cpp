#include "intellisense/IntelliSenseEngine.hpp"
#include "common/Diagnostics.hpp"
#include <algorithm>
#include <cctype>

namespace bminor {

namespace {

bool isIdentChar(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    return std::isalnum(uc) || c == '_';
}

char toLowerAscii(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

/// AST visitor that locates the exact Identifier node covering (line, column)
class IdentifierFinder : public ASTVisitor {
public:
    size_t targetLine;
    size_t targetCol;
    const Identifier* found{nullptr};

    IdentifierFinder(size_t line, size_t col) : targetLine(line), targetCol(col) {}

    void checkId(const Identifier* id) {
        if (!id || found) return;
        if (id->span().contains(targetLine, targetCol)) {
            found = id;
        }
    }

    void visit(Program& node) override {
        for (const auto& decl : node.declarations) {
            if (decl && !found) decl->accept(*this);
        }
    }

    void visit(VarDecl& node) override {
        checkId(node.id.get());
        if (!found && node.type) node.type->accept(*this);
        if (!found && node.init) node.init->accept(*this);
    }

    void visit(FuncDecl& node) override {
        checkId(node.id.get());
        if (!found && node.type && node.type->returnType) {
            node.type->returnType->accept(*this);
        }
        for (const auto& param : node.params) {
            if (param && !found) param->accept(*this);
        }
        if (!found && node.body) node.body->accept(*this);
    }

    void visit(Param& node) override {
        checkId(node.id.get());
        if (!found && node.type) node.type->accept(*this);
    }

    void visit(TypeNode& node) override {
        if (node.kind == TypeKind::ARRAY) {
            if (node.sizeExpr && !found) node.sizeExpr->accept(*this);
            if (node.elementType && !found) node.elementType->accept(*this);
        } else if (node.kind == TypeKind::FUNCTION) {
            if (node.returnType && !found) node.returnType->accept(*this);
            for (const auto& p : node.params) {
                if (p && !found) p->accept(*this);
            }
        }
    }

    void visit(BlockStmt& node) override {
        for (const auto& stmt : node.statements) {
            if (stmt && !found) stmt->accept(*this);
        }
    }

    void visit(IfStmt& node) override {
        if (node.condition && !found) node.condition->accept(*this);
        if (node.thenBranch && !found) node.thenBranch->accept(*this);
        if (node.elseBranch && !found) node.elseBranch->accept(*this);
    }

    void visit(ForStmt& node) override {
        if (node.init && !found) node.init->accept(*this);
        if (node.condition && !found) node.condition->accept(*this);
        if (node.step && !found) node.step->accept(*this);
        if (node.body && !found) node.body->accept(*this);
    }

    void visit(WhileStmt& node) override {
        if (node.condition && !found) node.condition->accept(*this);
        if (node.body && !found) node.body->accept(*this);
    }

    void visit(ReturnStmt& node) override {
        if (node.expr && !found) node.expr->accept(*this);
    }

    void visit(PrintStmt& node) override {
        for (const auto& arg : node.args) {
            if (arg && !found) arg->accept(*this);
        }
    }

    void visit(ExprStmt& node) override {
        if (node.expr && !found) node.expr->accept(*this);
    }

    void visit(AssignExpr& node) override {
        if (node.lhs && !found) node.lhs->accept(*this);
        if (node.rhs && !found) node.rhs->accept(*this);
    }

    void visit(BinaryExpr& node) override {
        if (node.lhs && !found) node.lhs->accept(*this);
        if (node.rhs && !found) node.rhs->accept(*this);
    }

    void visit(UnaryExpr& node) override {
        if (node.operand && !found) node.operand->accept(*this);
    }

    void visit(PostfixExpr& node) override {
        if (node.operand && !found) node.operand->accept(*this);
    }

    void visit(CallExpr& node) override {
        if (node.callee && !found) node.callee->accept(*this);
        for (const auto& arg : node.args) {
            if (arg && !found) arg->accept(*this);
        }
    }

    void visit(ArrayIndexExpr& node) override {
        if (node.array && !found) node.array->accept(*this);
        if (node.index && !found) node.index->accept(*this);
    }

    void visit(ArrayInitExpr& node) override {
        for (const auto& elem : node.elements) {
            if (elem && !found) elem->accept(*this);
        }
    }

    void visit(Identifier& node) override {
        checkId(&node);
    }

    void visit(IntLiteral& /*node*/) override {}
    void visit(BoolLiteral& /*node*/) override {}
    void visit(CharLiteral& /*node*/) override {}
    void visit(StringLiteral& /*node*/) override {}
};

} // anonymous namespace

IntelliSenseEngine::IntelliSenseEngine(const std::string& sourceCode,
                                       const std::string& filename,
                                       const std::vector<Token>& allTokens,
                                       const Program* ast,
                                       const SymbolTable& symbolTable)
    : m_sourceCode(sourceCode),
      m_filename(filename),
      m_allTokens(allTokens),
      m_ast(ast),
      m_symbolTable(symbolTable) {}

std::string IntelliSenseEngine::extractLine(size_t lineNumber) const {
    if (m_sourceCode.empty() || lineNumber == 0) return "";
    size_t currentLine = 1;
    for (size_t i = 0; i < m_sourceCode.size(); ++i) {
        if (currentLine == lineNumber) {
            size_t startPos = i;
            while (i < m_sourceCode.size() && m_sourceCode[i] != '\n' && m_sourceCode[i] != '\r') {
                ++i;
            }
            return m_sourceCode.substr(startPos, i - startPos);
        }
        if (m_sourceCode[i] == '\n') {
            ++currentLine;
        } else if (m_sourceCode[i] == '\r') {
            if (i + 1 < m_sourceCode.size() && m_sourceCode[i + 1] == '\n') {
                ++i;
            }
            ++currentLine;
        }
    }
    return "";
}

void IntelliSenseEngine::extractPrefix(size_t line, size_t column,
                                       std::string& prefix, size_t& prefixStartCol) const {
    prefix.clear();
    prefixStartCol = column;
    std::string lineStr = extractLine(line);
    if (lineStr.empty() || column <= 1) {
        return;
    }

    size_t idx = std::min(column - 1, lineStr.size());
    size_t start = idx;
    while (start > 0 && isIdentChar(lineStr[start - 1])) {
        --start;
    }

    prefix = lineStr.substr(start, idx - start);
    prefixStartCol = start + 1; // 1-indexed column of first char of prefix
}

bool IntelliSenseEngine::isInsideCommentOrString(size_t line, size_t column) const {
    for (const auto& tok : m_allTokens) {
        if (tok.type == TokenType::COMMENT_SINGLE) {
            if (tok.location.line == line && column > tok.location.column) {
                return true;
            }
        } else if (tok.type == TokenType::COMMENT_BLOCK) {
            // Compute end line/col of multi-line block comment
            size_t curLine = tok.location.line;
            size_t curCol = tok.location.column;
            for (char c : tok.lexeme) {
                if (c == '\n') {
                    ++curLine;
                    curCol = 1;
                } else if (c != '\r') {
                    ++curCol;
                }
            }
            bool afterStart = (line > tok.location.line) ||
                              (line == tok.location.line && column > tok.location.column + 1);
            bool beforeEnd = (line < curLine) || (line == curLine && column < curCol);
            if (afterStart && beforeEnd) {
                return true;
            }
        } else if (tok.type == TokenType::STRING_LITERAL) {
            if (tok.location.line == line &&
                column > tok.location.column &&
                column < tok.location.column + tok.lexeme.size()) {
                return true;
            }
        }
    }
    return false;
}

std::vector<const Token*> IntelliSenseEngine::collectTokensBefore(size_t line, size_t column) const {
    std::vector<const Token*> result;
    for (const auto& tok : m_allTokens) {
        if (tok.isTrivia() || tok.type == TokenType::END_OF_FILE) {
            continue;
        }
        if (tok.location.isBefore(line, column)) {
            result.push_back(&tok);
        } else {
            break;
        }
    }
    return result;
}

bool IntelliSenseEngine::isTypeContext(const std::vector<const Token*>& prevTokens) const {
    if (prevTokens.empty()) return false;

    const Token* last = prevTokens.back();
    if (last->type == TokenType::COLON || last->type == TokenType::KW_FUNCTION) {
        return true;
    }

    // Check for `array [ expr? ] |`
    if (last->type == TokenType::RBRACKET) {
        int bracketDepth = 0;
        for (size_t i = prevTokens.size(); i > 0; --i) {
            const Token* tok = prevTokens[i - 1];
            if (tok->type == TokenType::RBRACKET) {
                ++bracketDepth;
            } else if (tok->type == TokenType::LBRACKET) {
                --bracketDepth;
                if (bracketDepth == 0) {
                    if (i >= 2 && prevTokens[i - 2]->type == TokenType::KW_ARRAY) {
                        return true;
                    }
                    break;
                }
            }
        }
    }

    return false;
}

IntelliSenseEngine::CallContext IntelliSenseEngine::detectCallContext(
    const std::vector<const Token*>& prevTokens, const Scope* activeScope) const {
    CallContext ctx;
    if (prevTokens.empty()) return ctx;

    int parenDepth = 0;
    int bracketDepth = 0;
    int braceDepth = 0;
    size_t commaCount = 0;

    for (size_t i = prevTokens.size(); i > 0; --i) {
        const Token* tok = prevTokens[i - 1];
        switch (tok->type) {
            case TokenType::RPAREN:
                ++parenDepth;
                break;
            case TokenType::LPAREN:
                if (parenDepth > 0) {
                    --parenDepth;
                } else if (bracketDepth == 0 && braceDepth == 0) {
                    // Found enclosing '(' — check if preceded by a function identifier
                    if (i >= 2 && prevTokens[i - 2]->type == TokenType::IDENTIFIER) {
                        const std::string& calleeName = prevTokens[i - 2]->lexeme;
                        const Symbol* sym = activeScope ? activeScope->lookup(calleeName) : nullptr;
                        if (!sym) {
                            sym = m_symbolTable.globalScope()->lookup(calleeName);
                        }
                        if (sym && sym->kind == SymbolKind::Function && sym->type && sym->type->isFunction()) {
                            ctx.inCall = true;
                            ctx.calleeName = calleeName;
                            ctx.argIndex = commaCount;
                            if (commaCount < sym->type->paramTypes.size()) {
                                ctx.expectedType = sym->type->paramTypes[commaCount];
                            }
                            return ctx;
                        }
                    }
                    // Not a call paren (e.g., `if (` or grouping `(a + `) — stop searching
                    return ctx;
                }
                break;
            case TokenType::RBRACKET:
                ++bracketDepth;
                break;
            case TokenType::LBRACKET:
                if (bracketDepth > 0) --bracketDepth;
                break;
            case TokenType::RBRACE:
                ++braceDepth;
                break;
            case TokenType::LBRACE:
                if (braceDepth > 0) {
                    --braceDepth;
                } else {
                    return ctx; // Reached enclosing block start
                }
                break;
            case TokenType::SEMICOLON:
                if (parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
                    return ctx; // Crossed statement boundary
                }
                break;
            case TokenType::COMMA:
                if (parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
                    ++commaCount;
                }
                break;
            default:
                break;
        }
    }

    return ctx;
}

int IntelliSenseEngine::computeMatchScore(const std::string& candidate, const std::string& prefix) {
    if (prefix.empty()) {
        return 100;
    }

    // 1. Exact case-sensitive prefix match
    if (candidate.size() >= prefix.size() && candidate.compare(0, prefix.size(), prefix) == 0) {
        return (candidate.size() == prefix.size()) ? 550 : 500;
    }

    // 2. Case-insensitive prefix match
    if (candidate.size() >= prefix.size()) {
        bool ciPrefix = true;
        for (size_t i = 0; i < prefix.size(); ++i) {
            if (toLowerAscii(candidate[i]) != toLowerAscii(prefix[i])) {
                ciPrefix = false;
                break;
            }
        }
        if (ciPrefix) {
            return 350;
        }
    }

    // 3. Subsequence fuzzy match (case-insensitive)
    size_t pIdx = 0;
    int score = 150;
    size_t lastMatch = std::string::npos;
    for (size_t cIdx = 0; cIdx < candidate.size() && pIdx < prefix.size(); ++cIdx) {
        if (toLowerAscii(candidate[cIdx]) == toLowerAscii(prefix[pIdx])) {
            if (lastMatch != std::string::npos && cIdx == lastMatch + 1) {
                score += 15; // Consecutive character bonus
            } else if (cIdx == 0 || candidate[cIdx - 1] == '_') {
                score += 10; // Word-boundary bonus
            }
            lastMatch = cIdx;
            ++pIdx;
        }
    }

    if (pIdx == prefix.size()) {
        // Slightly prefer shorter candidates on fuzzy match
        int lengthPenalty = static_cast<int>(candidate.size() - prefix.size());
        return std::max(50, score - lengthPenalty);
    }

    return -1; // No match
}

std::vector<CompletionItem> IntelliSenseEngine::complete(size_t line, size_t column) const {
    std::vector<CompletionItem> items;
    if (line == 0 || column == 0) return items;

    if (isInsideCommentOrString(line, column)) {
        return items;
    }

    std::string prefix;
    size_t prefixStartCol = column;
    extractPrefix(line, column, prefix, prefixStartCol);

    auto prevTokens = collectTokensBefore(line, prefixStartCol);
    const Scope* activeScope = m_symbolTable.findScopeAt(line, column);
    SourceLocation cursorLoc(m_filename, line, prefixStartCol, 0);

    // ------------------------------------------------------------------------
    // Context 1: Type Context (after ':', 'function', or 'array [...]')
    // ------------------------------------------------------------------------
    if (isTypeContext(prevTokens)) {
        static const std::vector<std::pair<std::string, std::string>> bminorTypes = {
            {"integer",  "primitive type"},
            {"boolean",  "primitive type"},
            {"char",     "primitive type"},
            {"string",   "primitive type"},
            {"void",     "primitive type"},
            {"auto",     "type inference"},
            {"array",    "composite type"},
            {"function", "composite type"}
        };

        for (const auto& entry : bminorTypes) {
            int matchScore = computeMatchScore(entry.first, prefix);
            if (matchScore < 0) continue;
            CompletionItem item;
            item.label = entry.first;
            item.kind = "Type";
            item.detail = entry.second;
            item.expectedTypeMatch = true;
            item.score = matchScore + 100;
            items.push_back(std::move(item));
        }

        std::sort(items.begin(), items.end(), [](const CompletionItem& a, const CompletionItem& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.label < b.label;
        });
        return items;
    }

    // ------------------------------------------------------------------------
    // Context 2 & 3: Function Argument Context OR Expression/Statement Context
    // ------------------------------------------------------------------------
    CallContext callCtx = detectCallContext(prevTokens, activeScope);

    if (activeScope) {
        auto visibleSymbols = activeScope->collectVisibleSymbolsWithDepth(cursorLoc);
        for (const auto& pair : visibleSymbols) {
            const Symbol* sym = pair.first;
            int depth = pair.second;
            if (!sym) continue;

            int matchScore = computeMatchScore(sym->name, prefix);
            if (matchScore < 0) continue;

            CompletionItem item;
            item.label = sym->name;
            item.kind = symbolKindToString(sym->kind);
            if (sym->signature.has_value()) {
                item.detail = sym->signature->toString();
            } else if (sym->type) {
                item.detail = sym->type->toString();
            } else {
                item.detail = "<unknown>";
            }

            bool typeMatches = false;
            int typeBonus = 0;
            if (callCtx.inCall && callCtx.expectedType) {
                if (sym->kind == SymbolKind::Function) {
                    if (sym->type && sym->type->returnType &&
                        sym->type->returnType->exactEquals(*callCtx.expectedType)) {
                        typeMatches = true;
                        typeBonus = 950; // Callable returning expected type
                    }
                } else if (sym->type && sym->type->exactEquals(*callCtx.expectedType)) {
                    typeMatches = true;
                    typeBonus = 1000; // Direct variable/parameter of expected type
                }
            }

            int proximityBonus = std::max(0, 60 - depth * 15);
            int kindBonus = (sym->kind == SymbolKind::Function) ? 10 : 15;

            item.expectedTypeMatch = typeMatches;
            item.score = typeBonus + matchScore + proximityBonus + kindBonus;
            items.push_back(std::move(item));
        }
    }

    // Suggest relevant keywords
    if (callCtx.inCall) {
        // Inside function arguments, suggest boolean literals if a boolean is expected (or general literals)
        static const std::vector<std::string> boolKeywords = {"true", "false"};
        for (const auto& kw : boolKeywords) {
            int matchScore = computeMatchScore(kw, prefix);
            if (matchScore < 0) continue;
            bool boolMatch = callCtx.expectedType && callCtx.expectedType->isBoolean();
            CompletionItem item;
            item.label = kw;
            item.kind = "Keyword";
            item.detail = "boolean";
            item.expectedTypeMatch = boolMatch;
            item.score = (boolMatch ? 900 : 0) + matchScore;
            items.push_back(std::move(item));
        }
    } else {
        // General statement / expression keywords
        static const std::vector<std::pair<std::string, std::string>> stmtKeywords = {
            {"if",     "conditional statement"},
            {"else",   "conditional branch"},
            {"for",    "for loop"},
            {"while",  "while loop"},
            {"return", "return statement"},
            {"print",  "print statement"},
            {"true",   "boolean literal"},
            {"false",  "boolean literal"}
        };
        for (const auto& entry : stmtKeywords) {
            int matchScore = computeMatchScore(entry.first, prefix);
            if (matchScore < 0) continue;
            CompletionItem item;
            item.label = entry.first;
            item.kind = "Keyword";
            item.detail = entry.second;
            item.expectedTypeMatch = false;
            item.score = matchScore; // Ranked below matching symbols in scope
            items.push_back(std::move(item));
        }
    }

    std::sort(items.begin(), items.end(), [](const CompletionItem& a, const CompletionItem& b) {
        if (a.expectedTypeMatch != b.expectedTypeMatch) {
            return a.expectedTypeMatch > b.expectedTypeMatch;
        }
        if (a.score != b.score) {
            return a.score > b.score;
        }
        return a.label < b.label;
    });

    return items;
}

HoverInfo IntelliSenseEngine::buildHoverFromSymbol(const Symbol* sym) {
    HoverInfo info;
    if (!sym) return info;

    info.found = true;
    info.name = sym->name;
    info.kind = symbolKindToString(sym->kind);
    info.typeString = sym->type ? sym->type->toString() : "<unknown>";
    if (sym->signature.has_value()) {
        info.signature = sym->signature->toString();
    }
    info.definitionLoc = sym->definitionLoc;
    info.referenceCount = sym->references.size();
    info.scopeName = sym->scope ? sym->scope->name : "Global";
    return info;
}

HoverInfo IntelliSenseEngine::hover(size_t line, size_t column) const {
    if (line == 0 || column == 0) {
        return HoverInfo{};
    }

    // 1. Primary path: locate the exact AST Identifier node at (line, column)
    //    and use its semantic resolvedSymbol binding (exact under shadowing).
    if (m_ast) {
        IdentifierFinder finder(line, column);
        const_cast<Program*>(m_ast)->accept(finder);
        if (finder.found && finder.found->resolvedSymbol) {
            return buildHoverFromSymbol(finder.found->resolvedSymbol);
        }
    }

    // 2. Fallback path (incomplete / syntax-recovered code): locate IDENTIFIER token
    //    at (line, column) and look it up in the innermost enclosing Scope.
    for (const auto& tok : m_allTokens) {
        if (tok.type != TokenType::IDENTIFIER) continue;
        if (tok.location.line == line &&
            column >= tok.location.column &&
            column < tok.location.column + tok.lexeme.size()) {
            const Scope* scope = m_symbolTable.findScopeAt(line, column);
            if (scope) {
                if (const Symbol* sym = scope->lookup(tok.lexeme)) {
                    return buildHoverFromSymbol(sym);
                }
            }
            break;
        }
    }

    return HoverInfo{};
}

void IntelliSenseEngine::printCompletions(const std::vector<CompletionItem>& items,
                                          std::ostream& out, bool asJson) {
    if (asJson) {
        out << "[\n";
        for (size_t i = 0; i < items.size(); ++i) {
            const auto& item = items[i];
            out << "  {\n"
                << "    \"label\": \"" << escapeJsonString(item.label) << "\",\n"
                << "    \"kind\": \"" << escapeJsonString(item.kind) << "\",\n"
                << "    \"detail\": \"" << escapeJsonString(item.detail) << "\",\n"
                << "    \"expectedTypeMatch\": " << (item.expectedTypeMatch ? "true" : "false") << ",\n"
                << "    \"score\": " << item.score << "\n"
                << "  }";
            if (i + 1 < items.size()) out << ",";
            out << "\n";
        }
        out << "]\n";
        return;
    }

    out << "=== Code Completions (" << items.size() << " item(s)) ===\n";
    for (const auto& item : items) {
        out << "  " << item.label << " [" << item.kind << "] : " << item.detail;
        if (item.expectedTypeMatch) {
            out << " (type match)";
        }
        out << " [score=" << item.score << "]\n";
    }
}

void IntelliSenseEngine::printHover(const HoverInfo& info,
                                    std::ostream& out, bool asJson) {
    if (asJson) {
        if (!info.found) {
            out << "{\"found\": false}\n";
            return;
        }
        out << "{\n"
            << "  \"found\": true,\n"
            << "  \"name\": \"" << escapeJsonString(info.name) << "\",\n"
            << "  \"kind\": \"" << escapeJsonString(info.kind) << "\",\n"
            << "  \"type\": \"" << escapeJsonString(info.typeString) << "\",\n";
        if (info.signature.has_value()) {
            out << "  \"signature\": \"" << escapeJsonString(*info.signature) << "\",\n";
        } else {
            out << "  \"signature\": null,\n";
        }
        out << "  \"definition\": {\n"
            << "    \"file\": \"" << escapeJsonString(info.definitionLoc.filename) << "\",\n"
            << "    \"line\": " << info.definitionLoc.line << ",\n"
            << "    \"column\": " << info.definitionLoc.column << "\n"
            << "  },\n"
            << "  \"references\": " << info.referenceCount << ",\n"
            << "  \"scope\": \"" << escapeJsonString(info.scopeName) << "\"\n"
            << "}\n";
        return;
    }

    if (!info.found) {
        out << "No symbol found at cursor position.\n";
        return;
    }

    out << "=== Hover Info ===\n"
        << "  Symbol:     " << info.name << "\n"
        << "  Kind:       " << info.kind << "\n"
        << "  Type:       " << info.typeString << "\n";
    if (info.signature.has_value()) {
        out << "  Signature:  " << *info.signature << "\n";
    }
    out << "  Defined at: " << info.definitionLoc.toString() << "\n"
        << "  Scope:      " << info.scopeName << "\n"
        << "  References: " << info.referenceCount << "\n";
}

} // namespace bminor
