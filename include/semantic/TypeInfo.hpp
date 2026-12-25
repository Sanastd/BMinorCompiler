#ifndef BMINOR_TYPE_INFO_HPP
#define BMINOR_TYPE_INFO_HPP

#include "ast/AST.hpp"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bminor {

enum class SemanticTypeKind {
    INTEGER,
    BOOLEAN,
    CHAR,
    STRING,
    VOID,
    AUTO,
    ARRAY,
    FUNCTION,
    ERROR
};

const char* semanticTypeKindToString(SemanticTypeKind kind);

struct TypeInfo {
    SemanticTypeKind kind{SemanticTypeKind::ERROR};

    // For ARRAY:
    std::shared_ptr<TypeInfo> elementType;
    std::optional<int64_t> arraySize;

    // For FUNCTION:
    std::shared_ptr<TypeInfo> returnType;
    std::vector<std::shared_ptr<TypeInfo>> paramTypes;

    explicit TypeInfo(SemanticTypeKind k) : kind(k) {}

    // Static factories
    static std::shared_ptr<TypeInfo> Integer();
    static std::shared_ptr<TypeInfo> Boolean();
    static std::shared_ptr<TypeInfo> Char();
    static std::shared_ptr<TypeInfo> String();
    static std::shared_ptr<TypeInfo> Void();
    static std::shared_ptr<TypeInfo> Auto();
    static std::shared_ptr<TypeInfo> Error();

    static std::shared_ptr<TypeInfo> Array(std::shared_ptr<TypeInfo> elemType,
                                           std::optional<int64_t> size = std::nullopt);

    static std::shared_ptr<TypeInfo> Function(std::shared_ptr<TypeInfo> retType,
                                              std::vector<std::shared_ptr<TypeInfo>> params);

    /// Convert an AST TypeNode into its semantic TypeInfo representation
    static std::shared_ptr<TypeInfo> fromTypeNode(const TypeNode* node);

    // Predicates
    bool isError() const { return kind == SemanticTypeKind::ERROR; }
    bool isAuto() const { return kind == SemanticTypeKind::AUTO; }
    bool isVoid() const { return kind == SemanticTypeKind::VOID; }
    bool isArray() const { return kind == SemanticTypeKind::ARRAY; }
    bool isFunction() const { return kind == SemanticTypeKind::FUNCTION; }
    bool isNumeric() const { return kind == SemanticTypeKind::INTEGER; }
    bool isBoolean() const { return kind == SemanticTypeKind::BOOLEAN; }

    bool isPrimitive() const {
        return kind == SemanticTypeKind::INTEGER ||
               kind == SemanticTypeKind::BOOLEAN ||
               kind == SemanticTypeKind::CHAR ||
               kind == SemanticTypeKind::STRING ||
               kind == SemanticTypeKind::VOID;
    }

    /// Strict B-Minor equality comparability: rejects void, array, function, auto, error
    bool isComparableForEquality() const {
        return kind == SemanticTypeKind::INTEGER ||
               kind == SemanticTypeKind::BOOLEAN ||
               kind == SemanticTypeKind::CHAR ||
               kind == SemanticTypeKind::STRING;
    }

    /// Valid types for print statement arguments
    bool isPrintable() const {
        return kind == SemanticTypeKind::INTEGER ||
               kind == SemanticTypeKind::BOOLEAN ||
               kind == SemanticTypeKind::CHAR ||
               kind == SemanticTypeKind::STRING;
    }

    /// Strict structural equality (no implicit conversions).
    /// ERROR suppresses cascading mismatches by returning true.
    bool equals(const TypeInfo& other) const;

    /// Strict structural equality without ERROR wildcarding (used for completion ranking)
    bool exactEquals(const TypeInfo& other) const;

    std::string toString() const;
};

} // namespace bminor

#endif // BMINOR_TYPE_INFO_HPP
