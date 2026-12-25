#include "semantic/TypeInfo.hpp"
#include <sstream>

namespace bminor {

const char* semanticTypeKindToString(SemanticTypeKind kind) {
    switch (kind) {
        case SemanticTypeKind::INTEGER:  return "integer";
        case SemanticTypeKind::BOOLEAN:  return "boolean";
        case SemanticTypeKind::CHAR:     return "char";
        case SemanticTypeKind::STRING:   return "string";
        case SemanticTypeKind::VOID:     return "void";
        case SemanticTypeKind::AUTO:     return "auto";
        case SemanticTypeKind::ARRAY:    return "array";
        case SemanticTypeKind::FUNCTION: return "function";
        case SemanticTypeKind::ERROR:    return "<error>";
    }
    return "<unknown>";
}

std::shared_ptr<TypeInfo> TypeInfo::Integer() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::INTEGER);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Boolean() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::BOOLEAN);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Char() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::CHAR);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::String() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::STRING);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Void() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::VOID);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Auto() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::AUTO);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Error() {
    static auto inst = std::make_shared<TypeInfo>(SemanticTypeKind::ERROR);
    return inst;
}

std::shared_ptr<TypeInfo> TypeInfo::Array(std::shared_ptr<TypeInfo> elemType,
                                          std::optional<int64_t> size) {
    auto info = std::make_shared<TypeInfo>(SemanticTypeKind::ARRAY);
    info->elementType = elemType ? std::move(elemType) : Error();
    info->arraySize = size;
    return info;
}

std::shared_ptr<TypeInfo> TypeInfo::Function(std::shared_ptr<TypeInfo> retType,
                                             std::vector<std::shared_ptr<TypeInfo>> params) {
    auto info = std::make_shared<TypeInfo>(SemanticTypeKind::FUNCTION);
    info->returnType = retType ? std::move(retType) : Error();
    info->paramTypes = std::move(params);
    return info;
}

std::shared_ptr<TypeInfo> TypeInfo::fromTypeNode(const TypeNode* node) {
    if (!node) {
        return Error();
    }

    switch (node->kind) {
        case TypeKind::INTEGER:  return Integer();
        case TypeKind::BOOLEAN:  return Boolean();
        case TypeKind::CHAR:     return Char();
        case TypeKind::STRING:   return String();
        case TypeKind::VOID:     return Void();
        case TypeKind::AUTO:     return Auto();

        case TypeKind::ARRAY: {
            auto elem = fromTypeNode(node->elementType.get());
            std::optional<int64_t> size = std::nullopt;
            if (auto* intLit = dynamic_cast<const IntLiteral*>(node->sizeExpr.get())) {
                size = intLit->value;
            }
            return Array(std::move(elem), size);
        }

        case TypeKind::FUNCTION: {
            auto ret = fromTypeNode(node->returnType.get());
            std::vector<std::shared_ptr<TypeInfo>> params;
            params.reserve(node->params.size());
            for (const auto& p : node->params) {
                if (p && p->type) {
                    params.push_back(fromTypeNode(p->type.get()));
                } else {
                    params.push_back(Error());
                }
            }
            return Function(std::move(ret), std::move(params));
        }
    }
    return Error();
}

bool TypeInfo::equals(const TypeInfo& other) const {
    // Error sentinel suppresses cascading type errors
    if (isError() || other.isError()) {
        return true;
    }

    if (kind != other.kind) {
        return false;
    }

    switch (kind) {
        case SemanticTypeKind::INTEGER:
        case SemanticTypeKind::BOOLEAN:
        case SemanticTypeKind::CHAR:
        case SemanticTypeKind::STRING:
        case SemanticTypeKind::VOID:
        case SemanticTypeKind::AUTO:
        case SemanticTypeKind::ERROR:
            return true;

        case SemanticTypeKind::ARRAY: {
            if (!elementType || !other.elementType) {
                return false;
            }
            if (!elementType->equals(*other.elementType)) {
                return false;
            }
            // If both arrays specify constant sizes, they must match;
            // unsized array parameters (array [] T) match sized arrays (array [N] T).
            if (arraySize.has_value() && other.arraySize.has_value()) {
                return *arraySize == *other.arraySize;
            }
            return true;
        }

        case SemanticTypeKind::FUNCTION: {
            if (!returnType || !other.returnType) {
                return false;
            }
            if (!returnType->equals(*other.returnType)) {
                return false;
            }
            if (paramTypes.size() != other.paramTypes.size()) {
                return false;
            }
            for (size_t i = 0; i < paramTypes.size(); ++i) {
                if (!paramTypes[i] || !other.paramTypes[i] ||
                    !paramTypes[i]->equals(*other.paramTypes[i])) {
                    return false;
                }
            }
            return true;
        }
    }
    return false;
}

bool TypeInfo::exactEquals(const TypeInfo& other) const {
    if (isError() || other.isError() || isAuto() || other.isAuto()) {
        return false;
    }

    if (kind != other.kind) {
        return false;
    }

    switch (kind) {
        case SemanticTypeKind::INTEGER:
        case SemanticTypeKind::BOOLEAN:
        case SemanticTypeKind::CHAR:
        case SemanticTypeKind::STRING:
        case SemanticTypeKind::VOID:
            return true;

        case SemanticTypeKind::ARRAY: {
            if (!elementType || !other.elementType) {
                return false;
            }
            if (!elementType->exactEquals(*other.elementType)) {
                return false;
            }
            if (arraySize.has_value() && other.arraySize.has_value()) {
                return *arraySize == *other.arraySize;
            }
            return true;
        }

        case SemanticTypeKind::FUNCTION: {
            if (!returnType || !other.returnType || !returnType->exactEquals(*other.returnType)) {
                return false;
            }
            if (paramTypes.size() != other.paramTypes.size()) {
                return false;
            }
            for (size_t i = 0; i < paramTypes.size(); ++i) {
                if (!paramTypes[i] || !other.paramTypes[i] ||
                    !paramTypes[i]->exactEquals(*other.paramTypes[i])) {
                    return false;
                }
            }
            return true;
        }

        case SemanticTypeKind::AUTO:
        case SemanticTypeKind::ERROR:
            return false;
    }
    return false;
}

std::string TypeInfo::toString() const {
    switch (kind) {
        case SemanticTypeKind::INTEGER:
        case SemanticTypeKind::BOOLEAN:
        case SemanticTypeKind::CHAR:
        case SemanticTypeKind::STRING:
        case SemanticTypeKind::VOID:
        case SemanticTypeKind::AUTO:
        case SemanticTypeKind::ERROR:
            return semanticTypeKindToString(kind);

        case SemanticTypeKind::ARRAY: {
            std::ostringstream oss;
            oss << "array [";
            if (arraySize.has_value()) {
                oss << *arraySize;
            }
            oss << "] " << (elementType ? elementType->toString() : "<unknown>");
            return oss.str();
        }

        case SemanticTypeKind::FUNCTION: {
            std::ostringstream oss;
            oss << "(";
            for (size_t i = 0; i < paramTypes.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << (paramTypes[i] ? paramTypes[i]->toString() : "<unknown>");
            }
            oss << ") -> " << (returnType ? returnType->toString() : "<unknown>");
            return oss.str();
        }
    }
    return "<unknown>";
}

} // namespace bminor
