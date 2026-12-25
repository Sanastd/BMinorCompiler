#include "highlighter/SyntaxHighlighter.hpp"
#include "semantic/SymbolTable.hpp"
#include <unordered_set>
#include <unordered_map>

namespace bminor {

const char* highlightKindToString(HighlightKind kind) {
    switch (kind) {
        case HighlightKind::Keyword:            return "Keyword";
        case HighlightKind::TypeName:           return "TypeName";
        case HighlightKind::VariableIdentifier: return "VariableIdentifier";
        case HighlightKind::FunctionName:       return "FunctionName";
        case HighlightKind::IntegerLiteral:     return "IntegerLiteral";
        case HighlightKind::BooleanLiteral:     return "BooleanLiteral";
        case HighlightKind::StringCharLiteral:  return "StringCharLiteral";
        case HighlightKind::Operator:           return "Operator";
        case HighlightKind::Delimiter:          return "Delimiter";
        case HighlightKind::Comment:            return "Comment";
        case HighlightKind::Error:              return "Error";
        case HighlightKind::Whitespace:         return "Whitespace";
        case HighlightKind::Default:            return "Default";
    }
    return "Unknown";
}

namespace {

class ASTHighlightClassifier : public ASTVisitor {
public:
    std::unordered_map<size_t, HighlightKind> tokenKinds;
    std::unordered_set<std::string> functionNames;

    void visit(Program& node) override {
        for (const auto& decl : node.declarations) {
            if (decl) decl->accept(*this);
        }
    }

    void visit(VarDecl& node) override {
        if (node.id) {
            tokenKinds[node.id->tokenIndex] = HighlightKind::VariableIdentifier;
        }
        if (node.init) {
            node.init->accept(*this);
        }
    }

    void visit(FuncDecl& node) override {
        if (node.id) {
            tokenKinds[node.id->tokenIndex] = HighlightKind::FunctionName;
            functionNames.insert(node.id->name);
        }
        for (const auto& param : node.params) {
            if (param) param->accept(*this);
        }
        if (node.body) {
            node.body->accept(*this);
        }
    }

    void visit(Param& node) override {
        if (node.id) {
            tokenKinds[node.id->tokenIndex] = HighlightKind::VariableIdentifier;
        }
    }

    void visit(TypeNode& /*node*/) override {}

    void visit(BlockStmt& node) override {
        for (const auto& stmt : node.statements) {
            if (stmt) stmt->accept(*this);
        }
    }

    void visit(IfStmt& node) override {
        if (node.condition) node.condition->accept(*this);
        if (node.thenBranch) node.thenBranch->accept(*this);
        if (node.elseBranch) node.elseBranch->accept(*this);
    }

    void visit(ForStmt& node) override {
        if (node.init) node.init->accept(*this);
        if (node.condition) node.condition->accept(*this);
        if (node.step) node.step->accept(*this);
        if (node.body) node.body->accept(*this);
    }

    void visit(WhileStmt& node) override {
        if (node.condition) node.condition->accept(*this);
        if (node.body) node.body->accept(*this);
    }

    void visit(ReturnStmt& node) override {
        if (node.expr) node.expr->accept(*this);
    }

    void visit(PrintStmt& node) override {
        for (const auto& arg : node.args) {
            if (arg) arg->accept(*this);
        }
    }

    void visit(ExprStmt& node) override {
        if (node.expr) node.expr->accept(*this);
    }

    void visit(AssignExpr& node) override {
        if (node.lhs) node.lhs->accept(*this);
        if (node.rhs) node.rhs->accept(*this);
    }

    void visit(BinaryExpr& node) override {
        if (node.lhs) node.lhs->accept(*this);
        if (node.rhs) node.rhs->accept(*this);
    }

    void visit(UnaryExpr& node) override {
        if (node.operand) node.operand->accept(*this);
    }

    void visit(PostfixExpr& node) override {
        if (node.operand) node.operand->accept(*this);
    }

    void visit(CallExpr& node) override {
        if (node.callee) {
            auto* idNode = dynamic_cast<Identifier*>(node.callee.get());
            if (idNode) {
                tokenKinds[idNode->tokenIndex] = HighlightKind::FunctionName;
                functionNames.insert(idNode->name);
            } else {
                node.callee->accept(*this);
            }
        }
        for (const auto& arg : node.args) {
            if (arg) arg->accept(*this);
        }
    }

    void visit(ArrayIndexExpr& node) override {
        if (node.array) node.array->accept(*this);
        if (node.index) node.index->accept(*this);
    }

    void visit(ArrayInitExpr& node) override {
        for (const auto& elem : node.elements) {
            if (elem) elem->accept(*this);
        }
    }

    void visit(Identifier& node) override {
        if (node.resolvedSymbol) {
            tokenKinds[node.tokenIndex] = (node.resolvedSymbol->kind == SymbolKind::Function)
                                              ? HighlightKind::FunctionName
                                              : HighlightKind::VariableIdentifier;
            return;
        }
        if (tokenKinds.find(node.tokenIndex) == tokenKinds.end()) {
            if (functionNames.find(node.name) != functionNames.end()) {
                tokenKinds[node.tokenIndex] = HighlightKind::FunctionName;
            } else {
                tokenKinds[node.tokenIndex] = HighlightKind::VariableIdentifier;
            }
        }
    }

    void visit(IntLiteral& /*node*/) override {}
    void visit(BoolLiteral& /*node*/) override {}
    void visit(CharLiteral& /*node*/) override {}
    void visit(StringLiteral& /*node*/) override {}
};

} // anonymous namespace

std::vector<HighlightedSpan> SyntaxHighlighter::highlight(const std::vector<Token>& allTokens,
                                                         const Program* ast) {
    ASTHighlightClassifier classifier;
    if (ast) {
        const_cast<Program*>(ast)->accept(classifier);
    }

    std::vector<HighlightedSpan> spans;
    spans.reserve(allTokens.size());

    for (const auto& tok : allTokens) {
        if (tok.type == TokenType::END_OF_FILE) {
            continue;
        }

        HighlightKind kind = HighlightKind::Default;

        switch (tok.type) {
            case TokenType::WHITESPACE:
                kind = HighlightKind::Whitespace;
                break;

            case TokenType::COMMENT_SINGLE:
            case TokenType::COMMENT_BLOCK:
                kind = HighlightKind::Comment;
                break;

            case TokenType::INVALID:
                kind = HighlightKind::Error;
                break;

            case TokenType::IDENTIFIER: {
                auto it = classifier.tokenKinds.find(tok.tokenIndex);
                if (it != classifier.tokenKinds.end()) {
                    kind = it->second;
                } else if (classifier.functionNames.find(tok.lexeme) != classifier.functionNames.end()) {
                    kind = HighlightKind::FunctionName;
                } else {
                    kind = HighlightKind::VariableIdentifier;
                }
                break;
            }

            case TokenType::INT_LITERAL:
                kind = HighlightKind::IntegerLiteral;
                break;

            case TokenType::BOOL_LITERAL:
                kind = HighlightKind::BooleanLiteral;
                break;

            case TokenType::CHAR_LITERAL:
            case TokenType::STRING_LITERAL:
                kind = HighlightKind::StringCharLiteral;
                break;

            default:
                if (tok.isTypeKeyword()) {
                    kind = HighlightKind::TypeName;
                } else if (tok.isKeyword()) {
                    kind = HighlightKind::Keyword;
                } else if (tok.isOperator()) {
                    kind = HighlightKind::Operator;
                } else if (tok.isDelimiter()) {
                    kind = HighlightKind::Delimiter;
                } else {
                    kind = HighlightKind::Default;
                }
                break;
        }

        spans.emplace_back(kind, tok.lexeme, tok.location);
    }

    return spans;
}

} // namespace bminor
