#include "ast/AST.hpp"

namespace bminor {

const char* typeKindToString(TypeKind kind) {
    switch (kind) {
        case TypeKind::INTEGER:  return "integer";
        case TypeKind::BOOLEAN:  return "boolean";
        case TypeKind::CHAR:     return "char";
        case TypeKind::STRING:   return "string";
        case TypeKind::VOID:     return "void";
        case TypeKind::AUTO:     return "auto";
        case TypeKind::ARRAY:    return "array";
        case TypeKind::FUNCTION: return "function";
    }
    return "unknown";
}

std::string TypeNode::toString() const {
    switch (kind) {
        case TypeKind::INTEGER:
        case TypeKind::BOOLEAN:
        case TypeKind::CHAR:
        case TypeKind::STRING:
        case TypeKind::VOID:
        case TypeKind::AUTO:
            return typeKindToString(kind);

        case TypeKind::ARRAY: {
            std::string result = "array [";
            if (auto* intLit = dynamic_cast<const IntLiteral*>(sizeExpr.get())) {
                result += std::to_string(intLit->value);
            }
            result += "] ";
            if (elementType) {
                result += elementType->toString();
            }
            return result;
        }

        case TypeKind::FUNCTION: {
            std::string result = "function ";
            if (returnType) {
                result += returnType->toString();
            }
            result += " (";
            for (size_t i = 0; i < params.size(); ++i) {
                if (i > 0) result += ", ";
                if (params[i] && params[i]->type) {
                    if (params[i]->id) {
                        result += params[i]->id->name + ": ";
                    }
                    result += params[i]->type->toString();
                }
            }
            result += ")";
            return result;
        }
    }
    return "unknown";
}

} // namespace bminor
