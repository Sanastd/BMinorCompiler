#include "semantic/SemanticAnalyzer.hpp"

namespace bminor {

SemanticAnalyzer::SemanticAnalyzer(SymbolTable& symbolTable, DiagnosticEngine& diagnostics)
    : m_symTable(symbolTable), m_diag(diagnostics) {}

size_t SemanticAnalyzer::nodeLength(const ASTNode& node) {
    if (node.loc.line == node.endLoc.line && node.endLoc.column >= node.loc.column) {
        return node.endLoc.column - node.loc.column + 1;
    }
    return 1;
}

const char* SemanticAnalyzer::operatorSymbol(TokenType op) {
    switch (op) {
        case TokenType::PLUS:          return "+";
        case TokenType::MINUS:         return "-";
        case TokenType::STAR:          return "*";
        case TokenType::SLASH:         return "/";
        case TokenType::PERCENT:       return "%";
        case TokenType::CARET:         return "^";
        case TokenType::INCREMENT:     return "++";
        case TokenType::DECREMENT:     return "--";
        case TokenType::ASSIGN:        return "=";
        case TokenType::EQUAL:         return "==";
        case TokenType::NOT_EQUAL:     return "!=";
        case TokenType::LESS:          return "<";
        case TokenType::LESS_EQUAL:    return "<=";
        case TokenType::GREATER:       return ">";
        case TokenType::GREATER_EQUAL: return ">=";
        case TokenType::LOGICAL_AND:   return "&&";
        case TokenType::LOGICAL_OR:    return "||";
        case TokenType::LOGICAL_NOT:   return "!";
        default:                       return tokenTypeToString(op);
    }
}

FunctionSignature SemanticAnalyzer::buildSignature(
    const FuncDecl& funcDecl,
    const std::shared_ptr<TypeInfo>& retType,
    const std::vector<std::shared_ptr<TypeInfo>>& paramTypes) {
    FunctionSignature sig;
    sig.returnType = retType;
    sig.params.reserve(funcDecl.params.size());
    for (size_t i = 0; i < funcDecl.params.size(); ++i) {
        std::string pName = (funcDecl.params[i] && funcDecl.params[i]->id)
                                ? funcDecl.params[i]->id->name
                                : "";
        auto pType = (i < paramTypes.size()) ? paramTypes[i] : TypeInfo::Error();
        sig.params.emplace_back(std::move(pName), std::move(pType));
    }
    return sig;
}

void SemanticAnalyzer::analyze(Program& program) {
    collectGlobalDeclarations(program);
    program.accept(*this);
}

void SemanticAnalyzer::collectGlobalDeclarations(Program& program) {
    Scope* globalScope = m_symTable.globalScope();
    if (!program.loc.filename.empty()) {
        globalScope->span.start.filename = program.loc.filename;
        globalScope->span.end.filename = program.loc.filename;
    }

    for (const auto& decl : program.declarations) {
        if (!decl) continue;

        if (auto* varDecl = dynamic_cast<VarDecl*>(decl.get())) {
            if (!varDecl->id) continue;
            const std::string& name = varDecl->id->name;
            auto resolvedType = TypeInfo::fromTypeNode(varDecl->type.get());

            if (Symbol* existing = globalScope->lookupLocal(name)) {
                m_diag.error(varDecl->id->loc,
                             "Duplicate declaration of '" + name + "' (previously declared at " +
                             existing->definitionLoc.toString() + ")",
                             name.size(), DiagnosticPhase::Semantic);
                varDecl->typeAnnotation = resolvedType;
                varDecl->id->typeAnnotation = resolvedType;
                continue;
            }

            auto sym = std::make_unique<Symbol>(
                name, SymbolKind::Variable, resolvedType,
                varDecl->id->loc, name.size(), m_symTable.nextDeclOrder());
            sym->isInitialized = true;
            sym->isUsed = false;

            Symbol* symPtr = globalScope->define(std::move(sym));
            varDecl->resolvedSymbol = symPtr;
            varDecl->id->resolvedSymbol = symPtr;
            varDecl->typeAnnotation = resolvedType;
            varDecl->id->typeAnnotation = resolvedType;
        } else if (auto* funcDecl = dynamic_cast<FuncDecl*>(decl.get())) {
            if (!funcDecl->id) continue;
            const std::string& name = funcDecl->id->name;

            auto retType = (funcDecl->type && funcDecl->type->returnType)
                               ? TypeInfo::fromTypeNode(funcDecl->type->returnType.get())
                               : TypeInfo::Error();
            std::vector<std::shared_ptr<TypeInfo>> paramTypes;
            paramTypes.reserve(funcDecl->params.size());
            for (const auto& param : funcDecl->params) {
                auto pType = (param && param->type)
                                 ? TypeInfo::fromTypeNode(param->type.get())
                                 : TypeInfo::Error();
                paramTypes.push_back(pType);
            }

            auto funcType = TypeInfo::Function(retType, paramTypes);
            FunctionSignature sig = buildSignature(*funcDecl, retType, paramTypes);

            if (Symbol* existing = globalScope->lookupLocal(name)) {
                if (existing->kind != SymbolKind::Function) {
                    m_diag.error(funcDecl->id->loc,
                                 "Duplicate declaration of '" + name + "'",
                                 name.size(), DiagnosticPhase::Semantic);
                    continue;
                }

                if (!funcDecl->isPrototype() && existing->isDefined) {
                    m_diag.error(funcDecl->id->loc,
                                 "Duplicate function definition '" + name + "'",
                                 name.size(), DiagnosticPhase::Semantic);
                    continue;
                }

                if (!existing->type || !existing->type->equals(*funcType)) {
                    m_diag.error(funcDecl->id->loc,
                                 "Function '" + name + "' signature mismatch with previous declaration",
                                 name.size(), DiagnosticPhase::Semantic);
                    continue;
                }

                if (!funcDecl->isPrototype()) {
                    existing->isDefined = true;
                    existing->definitionLoc = funcDecl->id->loc;
                    existing->definitionLength = name.size();
                    existing->signature = sig;
                    existing->type = funcType;
                }
                funcDecl->resolvedSymbol = existing;
                funcDecl->id->resolvedSymbol = existing;
                funcDecl->typeAnnotation = existing->type;
                funcDecl->id->typeAnnotation = existing->type;
            } else {
                auto sym = std::make_unique<Symbol>(
                    name, SymbolKind::Function, funcType,
                    funcDecl->id->loc, name.size(), m_symTable.nextDeclOrder());
                sym->signature = sig;
                sym->isInitialized = true;
                sym->isPrototype = funcDecl->isPrototype();
                sym->isDefined = !funcDecl->isPrototype();

                Symbol* symPtr = globalScope->define(std::move(sym));
                funcDecl->resolvedSymbol = symPtr;
                funcDecl->id->resolvedSymbol = symPtr;
                funcDecl->typeAnnotation = funcType;
                funcDecl->id->typeAnnotation = funcType;
            }
        }
    }
}

void SemanticAnalyzer::visit(Program& node) {
    for (const auto& decl : node.declarations) {
        if (!decl) continue;
        if (dynamic_cast<VarDecl*>(decl.get()) != nullptr) {
            continue;
        }
        decl->accept(*this);
    }
}

void SemanticAnalyzer::validateTypeNode(const TypeNode* /*typeNode*/) {}
void SemanticAnalyzer::analyzeGlobalVarDecl(VarDecl& /*node*/) {}

void SemanticAnalyzer::visit(VarDecl& node) {
    analyzeLocalVarDecl(node);
}

void SemanticAnalyzer::analyzeLocalVarDecl(VarDecl& node) {
    if (!node.id) return;
    const std::string& name = node.id->name;
    auto declaredType = TypeInfo::fromTypeNode(node.type.get());

    Scope* scope = m_symTable.currentScope();
    if (Symbol* existing = scope->lookupLocal(name)) {
        m_diag.error(node.id->loc,
                     "Duplicate declaration of '" + name + "'",
                     name.size(), DiagnosticPhase::Semantic);
        return;
    }

    if (Symbol* outer = scope->lookupOuter(name)) {
        m_diag.warning(node.id->loc,
                       "Variable '" + name + "' shadows outer declaration at " +
                       outer->definitionLoc.toString(),
                       name.size(), DiagnosticPhase::Semantic);
    }

    auto sym = std::make_unique<Symbol>(
        name, SymbolKind::Variable, declaredType,
        node.id->loc, name.size(), m_symTable.nextDeclOrder());
    sym->isInitialized = (node.init != nullptr);
    sym->isUsed = false;

    Symbol* symPtr = scope->define(std::move(sym));
    node.resolvedSymbol = symPtr;
    node.id->resolvedSymbol = symPtr;
    node.typeAnnotation = declaredType;
    node.id->typeAnnotation = declaredType;
}

void SemanticAnalyzer::visit(FuncDecl& node) {
    if (node.isPrototype()) return;

    std::string funcName = node.id ? node.id->name : "<anonymous>";
    Scope* funcScope = m_symTable.enterScope(ScopeKind::Function, "function " + funcName, node.span());

    for (const auto& param : node.params) {
        if (param) param->accept(*this);
    }

    if (node.body) {
        for (const auto& stmt : node.body->statements) {
            if (stmt) stmt->accept(*this);
        }
    }

    checkUnusedVariables(funcScope);
    m_symTable.exitScope();
}

void SemanticAnalyzer::visit(Param& node) {
    if (!node.id) return;
    const std::string& name = node.id->name;
    auto pType = TypeInfo::fromTypeNode(node.type.get());

    Scope* scope = m_symTable.currentScope();
    if (scope->lookupLocal(name)) {
        m_diag.error(node.id->loc,
                     "Duplicate parameter '" + name + "'",
                     name.size(), DiagnosticPhase::Semantic);
        return;
    }

    auto sym = std::make_unique<Symbol>(
        name, SymbolKind::Parameter, pType,
        node.id->loc, name.size(), m_symTable.nextDeclOrder());
    sym->isInitialized = true;
    sym->isUsed = false;

    Symbol* symPtr = scope->define(std::move(sym));
    node.resolvedSymbol = symPtr;
    node.id->resolvedSymbol = symPtr;
}

void SemanticAnalyzer::visit(TypeNode& /*node*/) {}

void SemanticAnalyzer::visit(BlockStmt& node) {
    Scope* blockScope = m_symTable.enterScope(ScopeKind::Block, "block", node.span());
    for (const auto& stmt : node.statements) {
        if (stmt) stmt->accept(*this);
    }
    checkUnusedVariables(blockScope);
    m_symTable.exitScope();
}

void SemanticAnalyzer::visit(IfStmt& node) {
    if (node.thenBranch) node.thenBranch->accept(*this);
    if (node.elseBranch) node.elseBranch->accept(*this);
}

void SemanticAnalyzer::visit(ForStmt& node) {
    if (node.body) node.body->accept(*this);
}

void SemanticAnalyzer::visit(WhileStmt& node) {
    if (node.body) node.body->accept(*this);
}

void SemanticAnalyzer::visit(ReturnStmt& /*node*/) {}
void SemanticAnalyzer::visit(PrintStmt& /*node*/) {}
void SemanticAnalyzer::visit(ExprStmt& /*node*/) {}

std::shared_ptr<TypeInfo> SemanticAnalyzer::evaluateExpr(Expr* /*expr*/) {
    return TypeInfo::Error();
}

std::shared_ptr<TypeInfo> SemanticAnalyzer::checkInitializer(
    Expr* /*init*/, const std::shared_ptr<TypeInfo>& expectedType,
    const std::string& /*targetName*/, const SourceLocation& /*errLoc*/, size_t /*errLen*/) {
    return expectedType;
}

std::shared_ptr<TypeInfo> SemanticAnalyzer::checkArrayInitializer(
    ArrayInitExpr* /*init*/, const std::shared_ptr<TypeInfo>& expectedType) {
    return expectedType;
}

void SemanticAnalyzer::visit(AssignExpr& /*node*/) {}
void SemanticAnalyzer::visit(BinaryExpr& /*node*/) {}
void SemanticAnalyzer::visit(UnaryExpr& /*node*/) {}
void SemanticAnalyzer::visit(PostfixExpr& /*node*/) {}
void SemanticAnalyzer::visit(CallExpr& /*node*/) {}
void SemanticAnalyzer::visit(ArrayIndexExpr& /*node*/) {}
void SemanticAnalyzer::visit(ArrayInitExpr& /*node*/) {}

void SemanticAnalyzer::visit(Identifier& node) {
    if (Symbol* sym = m_symTable.currentScope()->lookup(node.name)) {
        node.resolvedSymbol = sym;
        sym->references.push_back(node.loc);
        sym->isUsed = true;
    }
}

void SemanticAnalyzer::visit(IntLiteral& /*node*/) {}
void SemanticAnalyzer::visit(BoolLiteral& /*node*/) {}
void SemanticAnalyzer::visit(CharLiteral& /*node*/) {}
void SemanticAnalyzer::visit(StringLiteral& /*node*/) {}

void SemanticAnalyzer::checkUnusedVariables(const Scope* scope) {
    if (!scope || scope->kind == ScopeKind::Global) return;

    for (const Symbol* sym : scope->orderedSymbols) {
        if (!sym) continue;
        if (sym->kind == SymbolKind::Variable && !sym->isUsed) {
            m_diag.info(sym->definitionLoc,
                        "Unused variable '" + sym->name + "'",
                        sym->definitionLength, DiagnosticPhase::Semantic);
        }
    }
}

} // namespace bminor