#include "semantic/SemanticAnalyzer.hpp"
#include <algorithm>
#include <limits>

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
    // Pass 1: Collect all top-level global declarations (enables forward function calls & prototypes)
    collectGlobalDeclarations(program);

    // Pass 2: Full lexical scope resolution, usage/init tracking, and strict type checking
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

            if (resolvedType->isVoid()) {
                m_diag.error(varDecl->id->loc,
                             "Variable '" + name + "' cannot have type 'void'",
                             name.size(), DiagnosticPhase::Semantic);
                resolvedType = TypeInfo::Error();
            }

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
            // Global variables default-initialize in B-Minor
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
                if (pType->isVoid()) {
                    SourceLocation pLoc = (param && param->id) ? param->id->loc : funcDecl->id->loc;
                    size_t pLen = (param && param->id) ? param->id->name.size() : 1;
                    m_diag.error(pLoc, "Parameter cannot have type 'void'", pLen, DiagnosticPhase::Semantic);
                    pType = TypeInfo::Error();
                } else if (pType->isAuto()) {
                    SourceLocation pLoc = (param && param->id) ? param->id->loc : funcDecl->id->loc;
                    size_t pLen = (param && param->id) ? param->id->name.size() : 1;
                    m_diag.error(pLoc, "Parameter cannot have type 'auto'", pLen, DiagnosticPhase::Semantic);
                    pType = TypeInfo::Error();
                }
                paramTypes.push_back(pType);
            }

            auto funcType = TypeInfo::Function(retType, paramTypes);
            FunctionSignature sig = buildSignature(*funcDecl, retType, paramTypes);

            if (Symbol* existing = globalScope->lookupLocal(name)) {
                if (existing->kind != SymbolKind::Function) {
                    m_diag.error(funcDecl->id->loc,
                                 "Duplicate declaration of '" + name + "' (conflicts with previous declaration at " +
                                 existing->definitionLoc.toString() + ")",
                                 name.size(), DiagnosticPhase::Semantic);
                    funcDecl->typeAnnotation = funcType;
                    funcDecl->id->typeAnnotation = funcType;
                    continue;
                }

                if (!funcDecl->isPrototype() && existing->isDefined) {
                    m_diag.error(funcDecl->id->loc,
                                 "Duplicate function definition '" + name + "' (previously defined at " +
                                 existing->definitionLoc.toString() + ")",
                                 name.size(), DiagnosticPhase::Semantic);
                    funcDecl->typeAnnotation = funcType;
                    funcDecl->id->typeAnnotation = funcType;
                    continue;
                }

                // Prototype + definition or duplicate prototypes: verify exact signature compatibility
                bool sigMatches = existing->type && existing->type->equals(*funcType);
                if (!sigMatches) {
                    m_diag.error(funcDecl->id->loc,
                                 "Function '" + name + "' signature mismatch with previous declaration at " +
                                 existing->definitionLoc.toString() + ": expected '" +
                                 (existing->type ? existing->type->toString() : "<unknown>") +
                                 "', got '" + funcType->toString() + "'",
                                 name.size(), DiagnosticPhase::Semantic);
                    funcDecl->resolvedSymbol = existing;
                    funcDecl->id->resolvedSymbol = existing;
                    funcDecl->typeAnnotation = funcType;
                    funcDecl->id->typeAnnotation = funcType;
                    continue;
                }

                // Compatible merge: update definition info when body is supplied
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
        if (auto* varDecl = dynamic_cast<VarDecl*>(decl.get())) {
            analyzeGlobalVarDecl(*varDecl);
        } else {
            decl->accept(*this);
        }
    }
}

void SemanticAnalyzer::validateTypeNode(const TypeNode* typeNode) {
    if (!typeNode) return;
    if (typeNode->kind == TypeKind::ARRAY) {
        if (typeNode->sizeExpr) {
            auto sizeType = evaluateExpr(typeNode->sizeExpr.get());
            if (!sizeType->isError() && !sizeType->isNumeric()) {
                m_diag.error(typeNode->sizeExpr->loc,
                             "Array size expression must be of type 'integer', got '" + sizeType->toString() + "'",
                             nodeLength(*typeNode->sizeExpr), DiagnosticPhase::Semantic);
            } else if (auto* intLit = dynamic_cast<const IntLiteral*>(typeNode->sizeExpr.get())) {
                if (intLit->value <= 0) {
                    m_diag.error(typeNode->sizeExpr->loc,
                                 "Array size must be a positive integer",
                                 nodeLength(*typeNode->sizeExpr), DiagnosticPhase::Semantic);
                }
            }
        }
        validateTypeNode(typeNode->elementType.get());
    } else if (typeNode->kind == TypeKind::FUNCTION) {
        validateTypeNode(typeNode->returnType.get());
        for (const auto& p : typeNode->params) {
            if (p && p->type) {
                validateTypeNode(p->type.get());
            }
        }
    }
}

void SemanticAnalyzer::analyzeGlobalVarDecl(VarDecl& node) {
    validateTypeNode(node.type.get());
    if (!node.id) return;

    const std::string& name = node.id->name;
    Symbol* sym = node.resolvedSymbol;
    auto declaredType = sym ? sym->type : TypeInfo::fromTypeNode(node.type.get());

    m_inGlobalVarInit = true;
    m_currentGlobalVarOrder = sym ? sym->declOrder : std::numeric_limits<size_t>::max();

    if (declaredType->isAuto()) {
        if (!node.init) {
            m_diag.error(node.id->loc,
                         "Variable '" + name + "' declared with 'auto' requires an initializer",
                         name.size(), DiagnosticPhase::Semantic);
            auto errType = TypeInfo::Error();
            if (sym) sym->type = errType;
            node.typeAnnotation = errType;
            node.id->typeAnnotation = errType;
        } else {
            auto initType = evaluateExpr(node.init.get());
            if (initType->isVoid()) {
                m_diag.error(node.init->loc,
                             "Cannot deduce 'auto' type for variable '" + name + "' from 'void' expression",
                             nodeLength(*node.init), DiagnosticPhase::Semantic);
                initType = TypeInfo::Error();
            }
            if (sym) sym->type = initType;
            node.typeAnnotation = initType;
            node.id->typeAnnotation = initType;
        }
    } else if (node.init) {
        checkInitializer(node.init.get(), declaredType, name, node.init->loc, nodeLength(*node.init));
    }

    m_inGlobalVarInit = false;
    m_currentGlobalVarOrder = 0;
}

void SemanticAnalyzer::visit(VarDecl& node) {
    analyzeLocalVarDecl(node);
}

void SemanticAnalyzer::analyzeLocalVarDecl(VarDecl& node) {
    validateTypeNode(node.type.get());
    if (!node.id) return;

    const std::string& name = node.id->name;
    auto declaredType = TypeInfo::fromTypeNode(node.type.get());

    if (declaredType->isVoid()) {
        m_diag.error(node.id->loc,
                     "Variable '" + name + "' cannot have type 'void'",
                     name.size(), DiagnosticPhase::Semantic);
        declaredType = TypeInfo::Error();
    }

    // Evaluate initializer BEFORE inserting variable into scope so `x: integer = x;`
    // resolves RHS `x` against outer scope (or reports Undefined) rather than itself.
    std::shared_ptr<TypeInfo> finalType = declaredType;
    if (declaredType->isAuto()) {
        if (!node.init) {
            m_diag.error(node.id->loc,
                         "Variable '" + name + "' declared with 'auto' requires an initializer",
                         name.size(), DiagnosticPhase::Semantic);
            finalType = TypeInfo::Error();
        } else {
            auto initType = evaluateExpr(node.init.get());
            if (initType->isVoid()) {
                m_diag.error(node.init->loc,
                             "Cannot deduce 'auto' type for variable '" + name + "' from 'void' expression",
                             nodeLength(*node.init), DiagnosticPhase::Semantic);
                finalType = TypeInfo::Error();
            } else {
                finalType = initType;
            }
        }
    } else if (node.init) {
        checkInitializer(node.init.get(), declaredType, name, node.init->loc, nodeLength(*node.init));
    }

    Scope* scope = m_symTable.currentScope();
    if (Symbol* existing = scope->lookupLocal(name)) {
        m_diag.error(node.id->loc,
                     "Duplicate declaration of '" + name + "' (previously declared at " +
                     existing->definitionLoc.toString() + ")",
                     name.size(), DiagnosticPhase::Semantic);
        node.typeAnnotation = finalType;
        node.id->typeAnnotation = finalType;
        return;
    }

    if (Symbol* outer = scope->lookupOuter(name)) {
        m_diag.warning(node.id->loc,
                       "Variable '" + name + "' shadows outer declaration at " +
                       outer->definitionLoc.toString(),
                       name.size(), DiagnosticPhase::Semantic);
    }

    auto sym = std::make_unique<Symbol>(
        name, SymbolKind::Variable, finalType,
        node.id->loc, name.size(), m_symTable.nextDeclOrder());
    // Arrays cannot be assigned wholesale in B-Minor, so treat declared arrays as initialized
    sym->isInitialized = (node.init != nullptr) || finalType->isArray() || finalType->isError();
    sym->isUsed = false;

    Symbol* symPtr = scope->define(std::move(sym));
    node.resolvedSymbol = symPtr;
    node.id->resolvedSymbol = symPtr;
    node.typeAnnotation = finalType;
    node.id->typeAnnotation = finalType;
}

void SemanticAnalyzer::visit(FuncDecl& node) {
    validateTypeNode(node.type.get());

    // Function prototypes have no body to analyze
    if (node.isPrototype()) {
        return;
    }

    FuncDecl* prevFunc = m_currentFunc;
    Symbol* prevFuncSym = m_currentFuncSymbol;
    auto prevRetType = m_currentReturnType;

    std::string funcName = node.id ? node.id->name : "<anonymous>";
    Scope* funcScope = m_symTable.enterScope(ScopeKind::Function, "function " + funcName, node.span());

    m_currentFunc = &node;
    m_currentFuncSymbol = node.resolvedSymbol;
    if (node.typeAnnotation && node.typeAnnotation->isFunction()) {
        m_currentReturnType = node.typeAnnotation->returnType;
    } else if (node.resolvedSymbol && node.resolvedSymbol->type && node.resolvedSymbol->type->isFunction()) {
        m_currentReturnType = node.resolvedSymbol->type->returnType;
    } else {
        m_currentReturnType = TypeInfo::Error();
    }

    // Register parameters in FunctionScope
    for (const auto& param : node.params) {
        if (!param) continue;
        param->accept(*this);
    }

    // Analyze body statements directly within FunctionScope so top-level locals share
    // scope with parameters (nested blocks still open child BlockScopes).
    if (node.body) {
        for (const auto& stmt : node.body->statements) {
            if (stmt) stmt->accept(*this);
        }
    }

    // If function return type was 'auto' and no return statement deduced a type, default to 'void'
    if (m_currentReturnType && m_currentReturnType->isAuto()) {
        m_currentReturnType = TypeInfo::Void();
        if (m_currentFuncSymbol && m_currentFuncSymbol->type && m_currentFuncSymbol->type->isFunction()) {
            m_currentFuncSymbol->type = TypeInfo::Function(
                m_currentReturnType, m_currentFuncSymbol->type->paramTypes);
            if (m_currentFuncSymbol->signature.has_value()) {
                m_currentFuncSymbol->signature->returnType = m_currentReturnType;
            }
            node.typeAnnotation = m_currentFuncSymbol->type;
            if (node.id) node.id->typeAnnotation = m_currentFuncSymbol->type;
        }
    }

    checkUnusedVariables(funcScope);
    m_symTable.exitScope();

    m_currentFunc = prevFunc;
    m_currentFuncSymbol = prevFuncSym;
    m_currentReturnType = prevRetType;
}

void SemanticAnalyzer::visit(Param& node) {
    if (!node.id) return;
    const std::string& name = node.id->name;
    auto pType = TypeInfo::fromTypeNode(node.type.get());
    if (pType->isVoid() || pType->isAuto()) {
        pType = TypeInfo::Error();
    }

    Scope* scope = m_symTable.currentScope();
    if (Symbol* existing = scope->lookupLocal(name)) {
        m_diag.error(node.id->loc,
                     "Duplicate parameter '" + name + "' (previously declared at " +
                     existing->definitionLoc.toString() + ")",
                     name.size(), DiagnosticPhase::Semantic);
        node.typeAnnotation = pType;
        node.id->typeAnnotation = pType;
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
    node.typeAnnotation = pType;
    node.id->typeAnnotation = pType;
}

void SemanticAnalyzer::visit(TypeNode& node) {
    validateTypeNode(&node);
}

void SemanticAnalyzer::visit(BlockStmt& node) {
    Scope* blockScope = m_symTable.enterScope(ScopeKind::Block, "block", node.span());
    for (const auto& stmt : node.statements) {
        if (stmt) stmt->accept(*this);
    }
    checkUnusedVariables(blockScope);
    m_symTable.exitScope();
}

void SemanticAnalyzer::visit(IfStmt& node) {
    if (node.condition) {
        auto condType = evaluateExpr(node.condition.get());
        if (!condType->isError() && !condType->isBoolean()) {
            m_diag.error(node.condition->loc,
                         "Condition in 'if' statement must be of type 'boolean', got '" +
                         condType->toString() + "'",
                         nodeLength(*node.condition), DiagnosticPhase::Semantic);
        }
    }
    if (node.thenBranch) node.thenBranch->accept(*this);
    if (node.elseBranch) node.elseBranch->accept(*this);
}

void SemanticAnalyzer::visit(ForStmt& node) {
    if (node.init) {
        evaluateExpr(node.init.get());
    }
    if (node.condition) {
        auto condType = evaluateExpr(node.condition.get());
        if (!condType->isError() && !condType->isBoolean()) {
            m_diag.error(node.condition->loc,
                         "Condition in 'for' loop must be of type 'boolean', got '" +
                         condType->toString() + "'",
                         nodeLength(*node.condition), DiagnosticPhase::Semantic);
        }
    }
    if (node.step) {
        evaluateExpr(node.step.get());
    }
    if (node.body) {
        node.body->accept(*this);
    }
}

void SemanticAnalyzer::visit(WhileStmt& node) {
    if (node.condition) {
        auto condType = evaluateExpr(node.condition.get());
        if (!condType->isError() && !condType->isBoolean()) {
            m_diag.error(node.condition->loc,
                         "Condition in 'while' loop must be of type 'boolean', got '" +
                         condType->toString() + "'",
                         nodeLength(*node.condition), DiagnosticPhase::Semantic);
        }
    }
    if (node.body) {
        node.body->accept(*this);
    }
}

void SemanticAnalyzer::visit(ReturnStmt& node) {
    if (!m_currentFunc || !m_currentReturnType) {
        m_diag.error(node.loc, "'return' statement outside of function", 6, DiagnosticPhase::Semantic);
        if (node.expr) evaluateExpr(node.expr.get());
        return;
    }

    const std::string funcName = m_currentFunc->id ? m_currentFunc->id->name : "<anonymous>";

    if (node.expr) {
        auto exprType = evaluateExpr(node.expr.get());
        node.typeAnnotation = exprType;

        if (m_currentReturnType->isAuto()) {
            if (!exprType->isError()) {
                m_currentReturnType = exprType;
                if (m_currentFuncSymbol && m_currentFuncSymbol->type &&
                    m_currentFuncSymbol->type->isFunction()) {
                    m_currentFuncSymbol->type = TypeInfo::Function(
                        m_currentReturnType, m_currentFuncSymbol->type->paramTypes);
                    if (m_currentFuncSymbol->signature.has_value()) {
                        m_currentFuncSymbol->signature->returnType = m_currentReturnType;
                    }
                    m_currentFunc->typeAnnotation = m_currentFuncSymbol->type;
                    if (m_currentFunc->id) {
                        m_currentFunc->id->typeAnnotation = m_currentFuncSymbol->type;
                    }
                }
            }
        } else if (m_currentReturnType->isVoid()) {
            m_diag.error(node.expr->loc,
                         "Return type mismatch: void function '" + funcName + "' cannot return a value",
                         nodeLength(*node.expr), DiagnosticPhase::Semantic);
        } else if (!exprType->isError() && !m_currentReturnType->isError() &&
                   !m_currentReturnType->equals(*exprType)) {
            m_diag.error(node.expr->loc,
                         "Return type mismatch in function '" + funcName + "': expected '" +
                         m_currentReturnType->toString() + "', got '" + exprType->toString() + "'",
                         nodeLength(*node.expr), DiagnosticPhase::Semantic);
        }
    } else {
        node.typeAnnotation = TypeInfo::Void();
        if (m_currentReturnType->isAuto()) {
            m_currentReturnType = TypeInfo::Void();
            if (m_currentFuncSymbol && m_currentFuncSymbol->type &&
                m_currentFuncSymbol->type->isFunction()) {
                m_currentFuncSymbol->type = TypeInfo::Function(
                    m_currentReturnType, m_currentFuncSymbol->type->paramTypes);
                if (m_currentFuncSymbol->signature.has_value()) {
                    m_currentFuncSymbol->signature->returnType = m_currentReturnType;
                }
                m_currentFunc->typeAnnotation = m_currentFuncSymbol->type;
                if (m_currentFunc->id) {
                    m_currentFunc->id->typeAnnotation = m_currentFuncSymbol->type;
                }
            }
        } else if (!m_currentReturnType->isVoid() && !m_currentReturnType->isError()) {
            m_diag.error(node.loc,
                         "Return type mismatch in function '" + funcName +
                         "': expected return value of type '" + m_currentReturnType->toString() + "'",
                         6, DiagnosticPhase::Semantic);
        }
    }
}

void SemanticAnalyzer::visit(PrintStmt& node) {
    for (const auto& arg : node.args) {
        if (!arg) continue;
        auto argType = evaluateExpr(arg.get());
        if (!argType->isError() && !argType->isPrintable()) {
            m_diag.error(arg->loc,
                         "Cannot print expression of type '" + argType->toString() + "'",
                         nodeLength(*arg), DiagnosticPhase::Semantic);
        }
    }
}

void SemanticAnalyzer::visit(ExprStmt& node) {
    if (node.expr) {
        evaluateExpr(node.expr.get());
    }
}

std::shared_ptr<TypeInfo> SemanticAnalyzer::evaluateExpr(Expr* expr) {
    if (!expr) {
        return TypeInfo::Error();
    }
    m_lastExprType = TypeInfo::Error();
    expr->accept(*this);
    if (!m_lastExprType) {
        m_lastExprType = TypeInfo::Error();
    }
    return m_lastExprType;
}

std::shared_ptr<TypeInfo> SemanticAnalyzer::checkInitializer(
    Expr* init, const std::shared_ptr<TypeInfo>& expectedType,
    const std::string& targetName, const SourceLocation& errLoc, size_t errLen) {
    if (!init) return expectedType;

    if (auto* arrInit = dynamic_cast<ArrayInitExpr*>(init)) {
        return checkArrayInitializer(arrInit, expectedType);
    }

    auto initType = evaluateExpr(init);
    if (!expectedType->isError() && !initType->isError() && !expectedType->equals(*initType)) {
        m_diag.error(errLoc,
                     "Type mismatch in initialization of '" + targetName + "': expected '" +
                     expectedType->toString() + "', got '" + initType->toString() + "'",
                     errLen, DiagnosticPhase::Semantic);
        return TypeInfo::Error();
    }
    return expectedType;
}

std::shared_ptr<TypeInfo> SemanticAnalyzer::checkArrayInitializer(
    ArrayInitExpr* init, const std::shared_ptr<TypeInfo>& expectedType) {
    if (!init) return TypeInfo::Error();

    if (!expectedType->isArray()) {
        if (!expectedType->isError()) {
            m_diag.error(init->loc,
                         "Array initializer cannot initialize non-array type '" +
                         expectedType->toString() + "'",
                         nodeLength(*init), DiagnosticPhase::Semantic);
        }
        // Still traverse elements to catch nested errors/references
        for (const auto& elem : init->elements) {
            if (elem) evaluateExpr(elem.get());
        }
        init->typeAnnotation = TypeInfo::Error();
        return TypeInfo::Error();
    }

    if (expectedType->arraySize.has_value() &&
        static_cast<int64_t>(init->elements.size()) != *expectedType->arraySize) {
        m_diag.error(init->loc,
                     "Array initializer has " + std::to_string(init->elements.size()) +
                     " element(s), expected " + std::to_string(*expectedType->arraySize),
                     nodeLength(*init), DiagnosticPhase::Semantic);
    }

    for (const auto& elem : init->elements) {
        if (!elem) continue;
        if (auto* nested = dynamic_cast<ArrayInitExpr*>(elem.get())) {
            checkArrayInitializer(nested, expectedType->elementType);
        } else {
            auto elemType = evaluateExpr(elem.get());
            if (!elemType->isError() && expectedType->elementType &&
                !expectedType->elementType->isError() &&
                !expectedType->elementType->equals(*elemType)) {
                m_diag.error(elem->loc,
                             "Array element type mismatch: expected '" +
                             expectedType->elementType->toString() + "', got '" +
                             elemType->toString() + "'",
                             nodeLength(*elem), DiagnosticPhase::Semantic);
            }
        }
    }

    init->typeAnnotation = expectedType;
    return expectedType;
}

void SemanticAnalyzer::visit(AssignExpr& node) {
    // Evaluate RHS first so `x = x + 1;` accurately warns if `x` was uninitialized!
    auto rhsType = evaluateExpr(node.rhs.get());

    if (auto* lhsId = dynamic_cast<Identifier*>(node.lhs.get())) {
        Symbol* sym = m_symTable.currentScope()->lookup(lhsId->name);
        if (!sym) {
            m_diag.error(lhsId->loc,
                         "Undefined symbol '" + lhsId->name + "'",
                         lhsId->name.size(), DiagnosticPhase::Semantic);
            lhsId->typeAnnotation = TypeInfo::Error();
            node.typeAnnotation = TypeInfo::Error();
            m_lastExprType = TypeInfo::Error();
            return;
        }

        lhsId->resolvedSymbol = sym;
        sym->references.push_back(lhsId->loc);
        lhsId->typeAnnotation = sym->type;

        if (sym->kind == SymbolKind::Function) {
            m_diag.error(lhsId->loc,
                         "Cannot assign to function '" + lhsId->name + "'",
                         lhsId->name.size(), DiagnosticPhase::Semantic);
            node.typeAnnotation = TypeInfo::Error();
            m_lastExprType = TypeInfo::Error();
            return;
        }

        if (sym->type && sym->type->isArray()) {
            m_diag.error(lhsId->loc,
                         "Cannot assign directly to array '" + lhsId->name + "'",
                         lhsId->name.size(), DiagnosticPhase::Semantic);
            node.typeAnnotation = TypeInfo::Error();
            m_lastExprType = TypeInfo::Error();
            return;
        }

        // Plain assignment initializes the variable without emitting a use-before-init warning
        sym->isInitialized = true;

        if (!sym->type->isError() && !rhsType->isError() && !sym->type->equals(*rhsType)) {
            m_diag.error(node.loc,
                         "Type mismatch in assignment to '" + lhsId->name + "': expected '" +
                         sym->type->toString() + "', got '" + rhsType->toString() + "'",
                         nodeLength(node), DiagnosticPhase::Semantic);
            node.typeAnnotation = TypeInfo::Error();
        } else {
            node.typeAnnotation = (sym->type->isError() || rhsType->isError())
                                      ? TypeInfo::Error()
                                      : sym->type;
        }
        m_lastExprType = node.typeAnnotation;
        return;
    }

    if (auto* lhsIdx = dynamic_cast<ArrayIndexExpr*>(node.lhs.get())) {
        auto lhsType = evaluateExpr(lhsIdx);
        if (!lhsType->isError() && !rhsType->isError() && !lhsType->equals(*rhsType)) {
            m_diag.error(node.loc,
                         "Type mismatch in array element assignment: expected '" +
                         lhsType->toString() + "', got '" + rhsType->toString() + "'",
                         nodeLength(node), DiagnosticPhase::Semantic);
            node.typeAnnotation = TypeInfo::Error();
        } else {
            node.typeAnnotation = (lhsType->isError() || rhsType->isError())
                                      ? TypeInfo::Error()
                                      : lhsType;
        }
        m_lastExprType = node.typeAnnotation;
        return;
    }

    // Invalid lvalue
    if (node.lhs) evaluateExpr(node.lhs.get());
    m_diag.error(node.lhs ? node.lhs->loc : node.loc,
                 "Left-hand side of assignment must be an assignable lvalue",
                 node.lhs ? nodeLength(*node.lhs) : 1, DiagnosticPhase::Semantic);
    node.typeAnnotation = TypeInfo::Error();
    m_lastExprType = TypeInfo::Error();
}

void SemanticAnalyzer::visit(BinaryExpr& node) {
    auto lhsType = evaluateExpr(node.lhs.get());
    auto rhsType = evaluateExpr(node.rhs.get());

    // Suppress cascading errors if either operand already failed
    if (lhsType->isError() || rhsType->isError()) {
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    const char* opStr = operatorSymbol(node.op);
    std::shared_ptr<TypeInfo> resultType = TypeInfo::Error();

    switch (node.op) {
        // Arithmetic: strictly integer -> integer
        case TokenType::PLUS:
        case TokenType::MINUS:
        case TokenType::STAR:
        case TokenType::SLASH:
        case TokenType::PERCENT:
        case TokenType::CARET:
            if (!lhsType->isNumeric() || !rhsType->isNumeric()) {
                m_diag.error(node.loc,
                             std::string("Arithmetic operator '") + opStr +
                             "' requires 'integer' operands, got '" + lhsType->toString() +
                             "' and '" + rhsType->toString() + "'",
                             nodeLength(node), DiagnosticPhase::Semantic);
                resultType = TypeInfo::Error();
            } else {
                resultType = TypeInfo::Integer();
            }
            break;

        // Logical: strictly boolean -> boolean
        case TokenType::LOGICAL_AND:
        case TokenType::LOGICAL_OR:
            if (!lhsType->isBoolean() || !rhsType->isBoolean()) {
                m_diag.error(node.loc,
                             std::string("Logical operator '") + opStr +
                             "' requires 'boolean' operands, got '" + lhsType->toString() +
                             "' and '" + rhsType->toString() + "'",
                             nodeLength(node), DiagnosticPhase::Semantic);
                resultType = TypeInfo::Error();
            } else {
                resultType = TypeInfo::Boolean();
            }
            break;

        // Relational / Ordering: strictly integer -> boolean
        case TokenType::LESS:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER:
        case TokenType::GREATER_EQUAL:
            if (!lhsType->isNumeric() || !rhsType->isNumeric()) {
                m_diag.error(node.loc,
                             std::string("Relational operator '") + opStr +
                             "' requires 'integer' operands, got '" + lhsType->toString() +
                             "' and '" + rhsType->toString() + "'",
                             nodeLength(node), DiagnosticPhase::Semantic);
                resultType = TypeInfo::Error();
            } else {
                resultType = TypeInfo::Boolean();
            }
            break;

        // Equality: exact same type, disallowing void, array, and function
        case TokenType::EQUAL:
        case TokenType::NOT_EQUAL:
            if (!lhsType->isComparableForEquality() || !rhsType->isComparableForEquality()) {
                const auto& badType = !lhsType->isComparableForEquality() ? lhsType : rhsType;
                m_diag.error(node.loc,
                             std::string("Equality operator '") + opStr +
                             "' cannot compare value of type '" + badType->toString() + "'",
                             nodeLength(node), DiagnosticPhase::Semantic);
                resultType = TypeInfo::Error();
            } else if (!lhsType->equals(*rhsType)) {
                m_diag.error(node.loc,
                             std::string("Equality operator '") + opStr +
                             "' requires operands of the same type, got '" +
                             lhsType->toString() + "' and '" + rhsType->toString() + "'",
                             nodeLength(node), DiagnosticPhase::Semantic);
                resultType = TypeInfo::Error();
            } else {
                resultType = TypeInfo::Boolean();
            }
            break;

        default:
            resultType = TypeInfo::Error();
            break;
    }

    node.typeAnnotation = resultType;
    m_lastExprType = resultType;
}

void SemanticAnalyzer::visit(UnaryExpr& node) {
    auto opType = evaluateExpr(node.operand.get());
    if (opType->isError()) {
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    std::shared_ptr<TypeInfo> resultType = TypeInfo::Error();
    if (node.op == TokenType::MINUS) {
        if (!opType->isNumeric()) {
            m_diag.error(node.loc,
                         "Unary '-' requires 'integer' operand, got '" + opType->toString() + "'",
                         nodeLength(node), DiagnosticPhase::Semantic);
        } else {
            resultType = TypeInfo::Integer();
        }
    } else if (node.op == TokenType::LOGICAL_NOT) {
        if (!opType->isBoolean()) {
            m_diag.error(node.loc,
                         "Unary '!' requires 'boolean' operand, got '" + opType->toString() + "'",
                         nodeLength(node), DiagnosticPhase::Semantic);
        } else {
            resultType = TypeInfo::Boolean();
        }
    }

    node.typeAnnotation = resultType;
    m_lastExprType = resultType;
}

void SemanticAnalyzer::visit(PostfixExpr& node) {
    const char* opStr = operatorSymbol(node.op);
    bool isLvalue = false;
    if (auto* id = dynamic_cast<Identifier*>(node.operand.get())) {
        Symbol* sym = m_symTable.currentScope()->lookup(id->name);
        isLvalue = (!sym || sym->kind != SymbolKind::Function);
    } else if (dynamic_cast<ArrayIndexExpr*>(node.operand.get()) != nullptr) {
        isLvalue = true;
    }

    auto opType = evaluateExpr(node.operand.get());
    if (!isLvalue) {
        m_diag.error(node.loc,
                     std::string("Postfix operator '") + opStr + "' requires an assignable lvalue",
                     nodeLength(node), DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    if (opType->isError()) {
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    if (!opType->isNumeric()) {
        m_diag.error(node.loc,
                     std::string("Postfix operator '") + opStr +
                     "' requires 'integer' operand, got '" + opType->toString() + "'",
                     nodeLength(node), DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    node.typeAnnotation = TypeInfo::Integer();
    m_lastExprType = TypeInfo::Integer();
}

void SemanticAnalyzer::visit(CallExpr& node) {
    auto calleeType = evaluateExpr(node.callee.get());
    if (node.callee) {
        node.resolvedSymbol = node.callee->resolvedSymbol;
    }

    // Evaluate all argument expressions regardless of callee status so references & inner errors are caught
    std::vector<std::shared_ptr<TypeInfo>> argTypes;
    argTypes.reserve(node.args.size());
    for (const auto& arg : node.args) {
        argTypes.push_back(evaluateExpr(arg.get()));
    }

    if (calleeType->isError()) {
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    if (!calleeType->isFunction()) {
        m_diag.error(node.callee ? node.callee->loc : node.loc,
                     "Expression of type '" + calleeType->toString() + "' is not callable",
                     node.callee ? nodeLength(*node.callee) : nodeLength(node),
                     DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    std::string calleeName = "<function>";
    if (auto* id = dynamic_cast<Identifier*>(node.callee.get())) {
        calleeName = id->name;
    }

    if (node.args.size() != calleeType->paramTypes.size()) {
        m_diag.error(node.loc,
                     "Wrong number of arguments in call to '" + calleeName + "': expected " +
                     std::to_string(calleeType->paramTypes.size()) + ", got " +
                     std::to_string(node.args.size()),
                     nodeLength(node), DiagnosticPhase::Semantic);
    }

    size_t checkCount = std::min(node.args.size(), calleeType->paramTypes.size());
    for (size_t i = 0; i < checkCount; ++i) {
        const auto& expectedParamType = calleeType->paramTypes[i];
        const auto& actualArgType = argTypes[i];
        if (!actualArgType->isError() && expectedParamType && !expectedParamType->isError() &&
            !expectedParamType->equals(*actualArgType)) {
            SourceLocation argLoc = node.args[i] ? node.args[i]->loc : node.loc;
            size_t argLen = node.args[i] ? nodeLength(*node.args[i]) : 1;
            m_diag.error(argLoc,
                         "Type mismatch in function call '" + calleeName + "' for argument " +
                         std::to_string(i + 1) + ": expected '" + expectedParamType->toString() +
                         "', got '" + actualArgType->toString() + "'",
                         argLen, DiagnosticPhase::Semantic);
        }
    }

    // Propagate the declared return type even when arguments fail, avoiding noisy downstream cascades
    auto retType = calleeType->returnType ? calleeType->returnType : TypeInfo::Error();
    node.typeAnnotation = retType;
    m_lastExprType = retType;
}

void SemanticAnalyzer::visit(ArrayIndexExpr& node) {
    auto arrType = evaluateExpr(node.array.get());
    auto idxType = evaluateExpr(node.index.get());

    if (!idxType->isError() && !idxType->isNumeric()) {
        SourceLocation idxLoc = node.index ? node.index->loc : node.loc;
        size_t idxLen = node.index ? nodeLength(*node.index) : 1;
        m_diag.error(idxLoc,
                     "Array index must be of type 'integer', got '" + idxType->toString() + "'",
                     idxLen, DiagnosticPhase::Semantic);
    }

    if (arrType->isError()) {
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    if (!arrType->isArray()) {
        m_diag.error(node.array ? node.array->loc : node.loc,
                     "Cannot index non-array type '" + arrType->toString() + "'",
                     node.array ? nodeLength(*node.array) : nodeLength(node),
                     DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    auto elemType = arrType->elementType ? arrType->elementType : TypeInfo::Error();
    node.typeAnnotation = elemType;
    m_lastExprType = elemType;
}

void SemanticAnalyzer::visit(ArrayInitExpr& node) {
    if (node.elements.empty()) {
        node.typeAnnotation = TypeInfo::Array(TypeInfo::Error(), 0);
        m_lastExprType = node.typeAnnotation;
        return;
    }

    std::shared_ptr<TypeInfo> commonElemType = nullptr;
    bool mismatch = false;
    for (const auto& elem : node.elements) {
        if (!elem) continue;
        auto elemType = evaluateExpr(elem.get());
        if (elemType->isError()) {
            mismatch = true;
            continue;
        }
        if (!commonElemType) {
            commonElemType = elemType;
        } else if (!commonElemType->equals(*elemType)) {
            m_diag.error(elem->loc,
                         "Inconsistent element type in array initializer: expected '" +
                         commonElemType->toString() + "', got '" + elemType->toString() + "'",
                         nodeLength(*elem), DiagnosticPhase::Semantic);
            mismatch = true;
        }
    }

    if (mismatch || !commonElemType) {
        node.typeAnnotation = TypeInfo::Error();
    } else {
        node.typeAnnotation = TypeInfo::Array(
            commonElemType, static_cast<int64_t>(node.elements.size()));
    }
    m_lastExprType = node.typeAnnotation;
}

void SemanticAnalyzer::visit(Identifier& node) {
    Symbol* sym = m_symTable.currentScope()->lookup(node.name);
    if (!sym) {
        m_diag.error(node.loc,
                     "Undefined symbol '" + node.name + "'",
                     node.name.size(), DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    // Disallow referencing a global variable in an earlier global variable's initializer
    if (m_inGlobalVarInit && sym->scope == m_symTable.globalScope() &&
        sym->kind == SymbolKind::Variable && sym->declOrder >= m_currentGlobalVarOrder) {
        m_diag.error(node.loc,
                     "Global variable '" + node.name + "' referenced before its declaration",
                     node.name.size(), DiagnosticPhase::Semantic);
        node.typeAnnotation = TypeInfo::Error();
        m_lastExprType = TypeInfo::Error();
        return;
    }

    node.resolvedSymbol = sym;
    sym->references.push_back(node.loc);
    sym->isUsed = true;

    if (sym->kind == SymbolKind::Variable && !sym->isInitialized &&
        sym->type && !sym->type->isError()) {
        m_diag.warning(node.loc,
                       "Variable '" + node.name + "' used before initialization",
                       node.name.size(), DiagnosticPhase::Semantic);
    }

    auto symType = sym->type ? sym->type : TypeInfo::Error();
    node.typeAnnotation = symType;
    m_lastExprType = symType;
}

void SemanticAnalyzer::visit(IntLiteral& node) {
    node.typeAnnotation = TypeInfo::Integer();
    m_lastExprType = TypeInfo::Integer();
}

void SemanticAnalyzer::visit(BoolLiteral& node) {
    node.typeAnnotation = TypeInfo::Boolean();
    m_lastExprType = TypeInfo::Boolean();
}

void SemanticAnalyzer::visit(CharLiteral& node) {
    node.typeAnnotation = TypeInfo::Char();
    m_lastExprType = TypeInfo::Char();
}

void SemanticAnalyzer::visit(StringLiteral& node) {
    node.typeAnnotation = TypeInfo::String();
    m_lastExprType = TypeInfo::String();
}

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
