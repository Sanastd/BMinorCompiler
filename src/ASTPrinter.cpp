#include "ast/ASTPrinter.hpp"
#include "semantic/SymbolTable.hpp"
#include "semantic/TypeInfo.hpp"
#include <functional>

namespace bminor {

ASTPrinter::ASTPrinter(std::ostream& out, bool showSemanticInfo)
    : m_out(out), m_showSemanticInfo(showSemanticInfo) {}

void ASTPrinter::print(ASTNode& node) {
    node.accept(*this);
}

void ASTPrinter::printIndent() const {
    for (int i = 0; i < m_indent; ++i) {
        m_out << "  ";
    }
}

void ASTPrinter::printAnnotations(const ASTNode& node) const {
    if (!m_showSemanticInfo) return;
    if (node.typeAnnotation) {
        m_out << " [type: " << node.typeAnnotation->toString() << "]";
    }
    if (node.resolvedSymbol) {
        m_out << " [sym: " << node.resolvedSymbol->name << "@"
              << node.resolvedSymbol->definitionLoc.line << ":"
              << node.resolvedSymbol->definitionLoc.column << "]";
    }
}

void ASTPrinter::withIndent(const std::function<void()>& fn) {
    ++m_indent;
    fn();
    --m_indent;
}

void ASTPrinter::visit(Program& node) {
    printIndent();
    m_out << "Program (" << node.declarations.size() << " declarations)\n";
    withIndent([&]() {
        for (const auto& decl : node.declarations) {
            if (decl) decl->accept(*this);
        }
    });
}

void ASTPrinter::visit(VarDecl& node) {
    printIndent();
    m_out << "VarDecl: " << (node.id ? node.id->name : "<anon>")
          << " : " << (node.type ? node.type->toString() : "<unknown-type>");
    printAnnotations(node);
    if (node.init) {
        m_out << " =\n";
        withIndent([&]() {
            node.init->accept(*this);
        });
    } else {
        m_out << " ;\n";
    }
}

void ASTPrinter::visit(FuncDecl& node) {
    printIndent();
    m_out << "FuncDecl: " << (node.id ? node.id->name : "<anon>")
          << " : " << (node.type ? node.type->toString() : "<unknown-type>");
    printAnnotations(node);
    m_out << "\n";

    withIndent([&]() {
        if (!node.params.empty()) {
            printIndent();
            m_out << "Parameters:\n";
            withIndent([&]() {
                for (const auto& param : node.params) {
                    if (param) param->accept(*this);
                }
            });
        }
        if (node.body) {
            printIndent();
            m_out << "Body:\n";
            withIndent([&]() {
                node.body->accept(*this);
            });
        } else {
            printIndent();
            m_out << "<prototype>\n";
        }
    });
}

void ASTPrinter::visit(Param& node) {
    printIndent();
    m_out << "Param: " << (node.id ? node.id->name : "<anon>")
          << " : " << (node.type ? node.type->toString() : "<unknown-type>");
    printAnnotations(node);
    m_out << "\n";
}

void ASTPrinter::visit(TypeNode& node) {
    printIndent();
    m_out << "Type: " << node.toString() << "\n";
}

void ASTPrinter::visit(BlockStmt& node) {
    printIndent();
    m_out << "BlockStmt (" << node.statements.size() << " statements)\n";
    withIndent([&]() {
        for (const auto& stmt : node.statements) {
            if (stmt) stmt->accept(*this);
        }
    });
}

void ASTPrinter::visit(IfStmt& node) {
    printIndent();
    m_out << "IfStmt\n";
    withIndent([&]() {
        printIndent();
        m_out << "Condition:\n";
        withIndent([&]() {
            if (node.condition) node.condition->accept(*this);
        });

        printIndent();
        m_out << "Then:\n";
        withIndent([&]() {
            if (node.thenBranch) node.thenBranch->accept(*this);
        });

        if (node.elseBranch) {
            printIndent();
            m_out << "Else:\n";
            withIndent([&]() {
                node.elseBranch->accept(*this);
            });
        }
    });
}

void ASTPrinter::visit(ForStmt& node) {
    printIndent();
    m_out << "ForStmt\n";
    withIndent([&]() {
        if (node.init) {
            printIndent();
            m_out << "Init:\n";
            withIndent([&]() { node.init->accept(*this); });
        }
        if (node.condition) {
            printIndent();
            m_out << "Condition:\n";
            withIndent([&]() { node.condition->accept(*this); });
        }
        if (node.step) {
            printIndent();
            m_out << "Step:\n";
            withIndent([&]() { node.step->accept(*this); });
        }
        if (node.body) {
            printIndent();
            m_out << "Body:\n";
            withIndent([&]() { node.body->accept(*this); });
        }
    });
}

void ASTPrinter::visit(WhileStmt& node) {
    printIndent();
    m_out << "WhileStmt\n";
    withIndent([&]() {
        printIndent();
        m_out << "Condition:\n";
        withIndent([&]() {
            if (node.condition) node.condition->accept(*this);
        });
        printIndent();
        m_out << "Body:\n";
        withIndent([&]() {
            if (node.body) node.body->accept(*this);
        });
    });
}

void ASTPrinter::visit(ReturnStmt& node) {
    printIndent();
    m_out << "ReturnStmt\n";
    if (node.expr) {
        withIndent([&]() {
            node.expr->accept(*this);
        });
    }
}

void ASTPrinter::visit(PrintStmt& node) {
    printIndent();
    m_out << "PrintStmt (" << node.args.size() << " args)\n";
    withIndent([&]() {
        for (const auto& arg : node.args) {
            if (arg) arg->accept(*this);
        }
    });
}

void ASTPrinter::visit(ExprStmt& node) {
    printIndent();
    m_out << "ExprStmt\n";
    if (node.expr) {
        withIndent([&]() {
            node.expr->accept(*this);
        });
    }
}

void ASTPrinter::visit(AssignExpr& node) {
    printIndent();
    m_out << "AssignExpr (=)";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        if (node.lhs) node.lhs->accept(*this);
        if (node.rhs) node.rhs->accept(*this);
    });
}

void ASTPrinter::visit(BinaryExpr& node) {
    printIndent();
    m_out << "BinaryExpr (" << tokenTypeToString(node.op) << ")";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        if (node.lhs) node.lhs->accept(*this);
        if (node.rhs) node.rhs->accept(*this);
    });
}

void ASTPrinter::visit(UnaryExpr& node) {
    printIndent();
    m_out << "UnaryExpr (" << tokenTypeToString(node.op) << ")";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        if (node.operand) node.operand->accept(*this);
    });
}

void ASTPrinter::visit(PostfixExpr& node) {
    printIndent();
    m_out << "PostfixExpr (" << tokenTypeToString(node.op) << ")";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        if (node.operand) node.operand->accept(*this);
    });
}

void ASTPrinter::visit(CallExpr& node) {
    printIndent();
    m_out << "CallExpr";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        printIndent();
        m_out << "Callee:\n";
        withIndent([&]() {
            if (node.callee) node.callee->accept(*this);
        });
        if (!node.args.empty()) {
            printIndent();
            m_out << "Arguments:\n";
            withIndent([&]() {
                for (const auto& arg : node.args) {
                    if (arg) arg->accept(*this);
                }
            });
        }
    });
}

void ASTPrinter::visit(ArrayIndexExpr& node) {
    printIndent();
    m_out << "ArrayIndexExpr";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        printIndent();
        m_out << "Array:\n";
        withIndent([&]() {
            if (node.array) node.array->accept(*this);
        });
        printIndent();
        m_out << "Index:\n";
        withIndent([&]() {
            if (node.index) node.index->accept(*this);
        });
    });
}

void ASTPrinter::visit(ArrayInitExpr& node) {
    printIndent();
    m_out << "ArrayInitExpr (" << node.elements.size() << " elements)";
    printAnnotations(node);
    m_out << "\n";
    withIndent([&]() {
        for (const auto& elem : node.elements) {
            if (elem) elem->accept(*this);
        }
    });
}

void ASTPrinter::visit(Identifier& node) {
    printIndent();
    m_out << "Identifier: " << node.name;
    printAnnotations(node);
    m_out << "\n";
}

void ASTPrinter::visit(IntLiteral& node) {
    printIndent();
    m_out << "IntLiteral: " << node.value;
    printAnnotations(node);
    m_out << "\n";
}

void ASTPrinter::visit(BoolLiteral& node) {
    printIndent();
    m_out << "BoolLiteral: " << (node.value ? "true" : "false");
    printAnnotations(node);
    m_out << "\n";
}

void ASTPrinter::visit(CharLiteral& node) {
    printIndent();
    m_out << "CharLiteral: " << node.rawLexeme;
    printAnnotations(node);
    m_out << "\n";
}

void ASTPrinter::visit(StringLiteral& node) {
    printIndent();
    m_out << "StringLiteral: " << node.rawLexeme;
    printAnnotations(node);
    m_out << "\n";
}

} // namespace bminor
