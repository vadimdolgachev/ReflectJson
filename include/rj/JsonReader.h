#pragma once

#include <rj/JsonAdapter.h>
#include <rj/MetaClass.h>
#include <rj/detail/JsonMap.h>
#include <rj/detail/JsonSchema.h>
#include <rj/detail/ContainerTraits.h>
#include <rj/detail/JsonValidation.h>
#include <rj/detail/JsonValue.h>

#include <istream>
#include <iterator>
#include <limits>
#include <locale>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace rj {
    class JsonError final : public std::runtime_error {
    public:
        explicit JsonError(const std::string &message);
    };

    namespace detail {
        inline std::wstring toWideString(std::string_view text) {
            std::wstring result;
            result.reserve(text.size());
            size_t offset = 0;
            char32_t codePoint = 0;
            while (offset < text.size()) {
                if (!decodeUtf8(text, offset, codePoint)) {
                    throw std::runtime_error("JsonReader: invalid UTF-8");
                }
                if constexpr (sizeof(wchar_t) >= 4) {
                    result.push_back(static_cast<wchar_t>(codePoint));
                } else if (codePoint <= 0xFFFFU) {
                    result.push_back(static_cast<wchar_t>(codePoint));
                } else {
                    const auto value = codePoint - 0x10000U;
                    result.push_back(static_cast<wchar_t>(0xD800U + (value >> 10U)));
                    result.push_back(static_cast<wchar_t>(0xDC00U + (value & 0x3FFU)));
                }
            }
            return result;
        }

        class PatternMatcher final {
        public:
            explicit PatternMatcher(std::string_view pattern) {
                try {
                    regex.imbue(std::locale::classic());
                    regex.assign(toWideString(pattern), std::regex_constants::ECMAScript);
                } catch (const std::regex_error &) {
                    throw std::domain_error("JsonReader: invalid pattern");
                }
            }

            [[nodiscard]] bool matches(std::string_view text) const {
                return std::regex_search(toWideString(text), regex);
            }

        private:
            std::wregex regex;
        };

        template<typename T, bool MergePatchMode = false>
        void validateJson(const JsonValue &json);

        template<typename T, typename Json>
        void populateValue(Json &&json, T &value);

        struct VariantMemberView final {
            size_t index = 0;
            const JsonMember *value = nullptr;
        };

        template<typename Variant>
        VariantMemberView readVariantMember(const JsonValue &json) {
            if (json.getKind() != JsonKind::Object) {
                throw JsonError("Expected object");
            }

            const JsonMember *indexMember = nullptr;
            const JsonMember *valueMember = nullptr;
            for (const auto &member: json.asMembers()) {
                if (member.name == "index") {
                    indexMember = &member;
                } else if (member.name == "value") {
                    valueMember = &member;
                } else {
                    throw JsonError("Unknown field: " + member.name);
                }
            }
            if (indexMember == nullptr) {
                throw JsonError("Missing required field: index");
            }
            if (valueMember == nullptr) {
                throw JsonError("Missing required field: value");
            }

            size_t index = 0;
            switch (indexMember->value.getKind()) {
                case JsonKind::Int64:
                    if (indexMember->value.asInt64() < 0) {
                        throw JsonError("Variant index out of range");
                    }
                    index = static_cast<std::uint64_t>(indexMember->value.asInt64());
                    break;
                case JsonKind::UInt64:
                    index = indexMember->value.asUInt64();
                    break;
                default:
                    throw JsonError("Expected integer variant index");
            }
            if (index >= std::variant_size_v<Variant>) {
                throw JsonError("Variant index out of range");
            }
            return {.index = index, .value = valueMember};
        }

        template<typename Variant, size_t Index = 0>
        void validateVariantAlternative(const JsonValue &json, const size_t index) {
            if constexpr (Index < std::variant_size_v<Variant>) {
                if (index == Index) {
                    validateJson<std::variant_alternative_t<Index, Variant> >(json);
                } else {
                    validateVariantAlternative<Variant, Index + 1>(json, index);
                }
            } else {
                throw JsonError("Variant index out of range");
            }
        }

        template<typename Variant, size_t Index = 0>
        void populateVariantAlternative(const JsonValue &json, Variant &value, const size_t index) {
            if constexpr (Index < std::variant_size_v<Variant>) {
                if (index == Index) {
                    using Alternative = std::variant_alternative_t<Index, Variant>;
                    Alternative alternative{};
                    populateValue(json, alternative);
                    value.template emplace<Index>(std::move(alternative));
                } else {
                    populateVariantAlternative<Variant, Index + 1>(json, value, index);
                }
            } else {
                throw JsonError("Variant index out of range");
            }
        }

        float checkedFloat(double number);

        template<typename T, typename Integer>
        void validateInteger(const Integer number) {
            if constexpr (std::is_signed_v<Integer>) {
                if constexpr (!std::is_signed_v<T>) {
                    if (number < 0) {
                        throw JsonError("Negative integer for unsigned target");
                    }
                } else if constexpr (std::numeric_limits<T>::digits < std::numeric_limits<Integer>::digits) {
                    if (number < static_cast<Integer>(std::numeric_limits<T>::lowest())) {
                        throw JsonError("Integer out of range for target type");
                    }
                }
            }
            if constexpr (std::numeric_limits<T>::digits < std::numeric_limits<Integer>::digits) {
                if (number > static_cast<Integer>(std::numeric_limits<T>::max())) {
                    throw JsonError("Integer out of range for target type");
                }
            }
        }

        double numberAsDouble(const JsonValue &value);

        template<typename T>
        void validateNumber(const JsonValue &value) {
            const bool isNumber = value.getKind() == JsonKind::Int64
                                  || value.getKind() == JsonKind::UInt64
                                  || value.getKind() == JsonKind::Double;
            if (!isNumber) {
                throw JsonError("Expected number");
            }
            if constexpr (std::is_integral_v<T>) {
                switch (value.getKind()) {
                    case JsonKind::Int64:
                        detail::validateInteger<T>(value.asInt64());
                        break;
                    case JsonKind::UInt64:
                        detail::validateInteger<T>(value.asUInt64());
                        break;
                    default:
                        throw JsonError("Expected an integer value");
                }
            } else {
                if constexpr (std::is_same_v<T, float>) {
                    static_cast<void>(checkedFloat(numberAsDouble(value)));
                } else {
                    static_assert(std::numeric_limits<T>::digits >= std::numeric_limits<double>::digits
                                  && std::numeric_limits<T>::max_exponent >= std::numeric_limits<double>::max_exponent,
                                  "JsonReader: unsupported floating-point type");
                }
            }
        }

        template<typename T>
        void readNumber(const JsonValue &value, T &result) {
            if constexpr (std::is_integral_v<T>) {
                if (value.getKind() == JsonKind::Int64) {
                    result = static_cast<T>(value.asInt64());
                } else {
                    result = static_cast<T>(value.asUInt64());
                }
            } else {
                result = static_cast<T>(numberAsDouble(value));
            }
        }

        inline std::string fieldConstraintMessage(std::string_view fieldName,
                                                  std::string_view reason) {
            return "Field '" + std::string(fieldName) + "' " + std::string(reason);
        }

        inline std::string valueConstraintMessage(std::string_view fieldName,
                                                  const size_t depth,
                                                  std::string_view reason) {
            if (depth == 0) {
                return fieldConstraintMessage(fieldName, reason);
            }
            return "Element of field '" + std::string(fieldName) + "' " + std::string(reason);
        }

        inline void validateValueConstraints(const JsonValue &json,
                                             const JsonConstraints &constraints,
                                             std::string_view fieldName,
                                             const size_t depth,
                                             const PatternMatcher *matcher) {
            if (json.getKind() == JsonKind::Null) {
                return;
            }
            if (depth == constraints.valueDepth) {
                if (constraints.minimum || constraints.maximum) {
                    switch (json.getKind()) {
                        case JsonKind::Int64:
                            if (constraints.minimum && compareNumber(json.asInt64(), *constraints.minimum) < 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is below minimum"));
                            }
                            if (constraints.maximum && compareNumber(json.asInt64(), *constraints.maximum) > 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is above maximum"));
                            }
                            break;
                        case JsonKind::UInt64:
                            if (constraints.minimum && compareNumber(json.asUInt64(), *constraints.minimum) < 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is below minimum"));
                            }
                            if (constraints.maximum && compareNumber(json.asUInt64(), *constraints.maximum) > 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is above maximum"));
                            }
                            break;
                        case JsonKind::Double:
                            if (constraints.minimum && compareNumber(json.asDouble(), *constraints.minimum) < 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is below minimum"));
                            }
                            if (constraints.maximum && compareNumber(json.asDouble(), *constraints.maximum) > 0) {
                                throw JsonError(valueConstraintMessage(fieldName, depth, "is above maximum"));
                            }
                            break;
                        default:
                            break;
                    }
                }

                if (constraints.minLength || constraints.maxLength) {
                    if (json.getKind() == JsonKind::String) {
                        const auto length = codePointCount(json.asString());
                        if (constraints.minLength && length < *constraints.minLength) {
                            throw JsonError(valueConstraintMessage(fieldName, depth, "is shorter than minLength"));
                        }
                        if (constraints.maxLength && length > *constraints.maxLength) {
                            throw JsonError(valueConstraintMessage(fieldName, depth, "is longer than maxLength"));
                        }
                    }
                }

                if (constraints.pattern && matcher != nullptr && json.getKind() == JsonKind::String) {
                    if (!matcher->matches(json.asString())) {
                        throw JsonError(valueConstraintMessage(fieldName, depth, "does not match pattern"));
                    }
                }
                return;
            }
            if (depth < constraints.valueDepth && json.getKind() == JsonKind::Array) {
                for (const auto &element: json.asArray()) {
                    validateValueConstraints(element, constraints, fieldName, depth + 1, matcher);
                }
            }
        }

        inline void validateConstraints(const JsonValue &json,
                                        const JsonConstraints &constraints,
                                        std::string_view fieldName) {
            if (json.getKind() == JsonKind::Null) {
                return;
            }

            std::optional<PatternMatcher> matcher;
            if (constraints.pattern) {
                matcher.emplace(*constraints.pattern);
            }

            if (constraints.minItems || constraints.maxItems) {
                if (json.getKind() == JsonKind::Array) {
                    const auto size = json.asArray().size();
                    if (constraints.minItems && size < *constraints.minItems) {
                        throw JsonError(fieldConstraintMessage(fieldName, "has fewer items than minItems"));
                    }
                    if (constraints.maxItems && size > *constraints.maxItems) {
                        throw JsonError(fieldConstraintMessage(fieldName, "has more items than maxItems"));
                    }
                }
            }

            if (constraints.minimum || constraints.maximum
                || constraints.minLength || constraints.maxLength
                || constraints.pattern) {
                validateValueConstraints(json, constraints, fieldName, 0, matcher ? &*matcher : nullptr);
            }
        }

        template<typename T, bool MergePatchMode>
        void validateJson(const JsonValue &json) {
            using Value = std::remove_cv_t<T>;
            static_assert(!std::is_const_v<T>, "JsonReader does not support const targets");
            if constexpr (detail::is_json_adapted<Value>) {
                validateJson<typename JsonAdapter<Value>::Value>(json);
            } else if constexpr (std::is_same_v<Value, std::monostate>) {
                if (json.getKind() != JsonKind::Null) {
                    throw JsonError("Expected null");
                }
            } else if constexpr (is_json_variant<Value>) {
                const auto member = readVariantMember<Value>(json);
                validateVariantAlternative<Value>(member.value->value, member.index);
            } else if constexpr (is_json_map<Value> || is_json_unordered_map<Value>) {
                using Key = Value::key_type;
                using Mapped = Value::mapped_type;
                static_assert(detail::is_json_map_key<Key>, "JsonReader: unsupported map key type");
                if (json.getKind() != JsonKind::Object) {
                    throw JsonError("Expected object");
                }
                std::vector<Key> keys;
                for (const auto &[name, value]: json.asMembers()) {
                    auto key = mapKeyFromString<Key>(name);
                    if (!key) {
                        throw JsonError("Unknown map key: " + name);
                    }
                    for (const auto &existing: keys) {
                        if (existing == *key) {
                            throw JsonError("Duplicate map key: " + name);
                        }
                    }
                    keys.push_back(std::move(*key));
                    validateJson<Mapped>(value);
                }
            } else if constexpr (std::is_same_v<Value, std::nullptr_t>) {
                if (json.getKind() != JsonKind::Null) {
                    throw JsonError("Expected null");
                }
            } else if constexpr (std::is_same_v<Value, bool>) {
                if (json.getKind() != JsonKind::Boolean) {
                    throw JsonError("Expected boolean");
                }
            } else if constexpr (std::is_integral_v<Value> || std::is_floating_point_v<Value>) {
                detail::validateNumber<Value>(json);
            } else if constexpr (std::is_same_v<Value, std::string>) {
                if (json.getKind() != JsonKind::String) {
                    throw JsonError("Expected string");
                }
            } else if constexpr (std::is_same_v<Value, std::string_view>) {
                static_assert(false, "JsonReader does not support std::string_view targets");
            } else if constexpr (is_json_optional<Value>) {
                if (json.getKind() != JsonKind::Null) {
                    detail::validateJson<typename Value::value_type, MergePatchMode>(json);
                }
            } else if constexpr (is_json_array<Value>) {
                if (json.getKind() != JsonKind::Array) {
                    throw JsonError("Expected array");
                }
                const auto &elements = json.asArray();
                if constexpr (std::is_array_v<Value>) {
                    if (elements.size() != std::extent_v<Value>) {
                        throw JsonError("Fixed array length mismatch");
                    }
                } else if constexpr (!is_vector<Value>) {
                    if (elements.size() != std::tuple_size_v<Value>) {
                        throw JsonError("Fixed array length mismatch");
                    }
                }
                for (const auto &element: elements) {
                    if constexpr (std::is_array_v<Value>) {
                        detail::validateJson<std::remove_extent_t<Value> >(element);
                    } else {
                        detail::validateJson<typename Value::value_type>(element);
                    }
                }
            } else if constexpr (std::is_class_v<Value>) {
                if (json.getKind() != JsonKind::Object) {
                    throw JsonError("Expected object");
                }
                std::unordered_map<std::string_view, const JsonMember *> remaining;
                const auto &members = json.asMembers();
                for (const auto &member: members) {
                    remaining.emplace(member.name, &member);
                }
                size_t index = 0;
                template for (constexpr auto field: JsonMetaClass<Value>::fields) {
                    using Field = [:std::meta::type_of(field.reflection):];
                    const auto &property = JsonMetaClass<Value>::properties[index++];
                    const auto found = remaining.find(property.name);
                    if (found == remaining.end()) {
                        if constexpr (!is_json_optional<std::remove_cvref_t<Field> > && !MergePatchMode) {
                            throw JsonError("Missing required field: " + std::string(property.name));
                        }
                    } else {
                        detail::validateJson<Field, MergePatchMode>(found->second->value);
                        constexpr auto constraints = jsonConstraintsOf<Field>(field.reflection);
                        static_assert(constraints.error.empty(), constraints.error);
                        detail::validateConstraints(found->second->value, constraints, property.name);
                        remaining.erase(found);
                    }
                }
                for (const auto name: JsonMetaClass<Value>::ignoredNames) {
                    remaining.erase(name);
                }
                for (const auto &[name, _]: members) {
                    if (remaining.contains(name)) {
                        throw JsonError("Unknown field: " + name);
                    }
                }
            } else if constexpr (std::is_enum_v<Value>) {
                if (json.getKind() != JsonKind::String) {
                    throw JsonError("Expected string");
                }
                if (!JsonMetaEnum<Value>::fromString(json.asString())) {
                    throw JsonError("Enum not found: " + json.asString());
                }
            } else {
                static_assert(false, "JsonReader: unsupported type");
            }
        }

        template<typename T, typename Json>
        void populateValue(Json &&json, T &value) {
            using Value = std::remove_cvref_t<T>;
            static_assert(!std::is_const_v<T>, "JsonReader does not support const targets");
            if constexpr (detail::is_json_adapted<Value>) {
                using Wire = JsonAdapter<Value>::Value;
                Wire wire{};
                populateValue(std::forward<Json>(json), wire);
                if constexpr (requires { JsonAdapter<Value>::validate(wire); }) {
                    JsonAdapter<Value>::validate(wire);
                }
                if constexpr (requires { JsonAdapter<Value>::fromJson(wire, value); }) {
                    JsonAdapter<Value>::fromJson(wire, value);
                } else {
                    value = JsonAdapter<Value>::fromJson(wire);
                }
            } else if constexpr (std::is_same_v<Value, std::monostate>) {
                value = std::monostate{};
            } else if constexpr (is_json_variant<Value>) {
                const auto member = readVariantMember<Value>(json);
                populateVariantAlternative<Value>(member.value->value, value, member.index);
            } else if constexpr (is_json_map<Value> || is_json_unordered_map<Value>) {
                using Key = Value::key_type;
                using Mapped = Value::mapped_type;
                static_assert(detail::is_json_map_key<Key>, "JsonReader: unsupported map key type");
                value.clear();
                if constexpr (is_json_unordered_map<Value>) {
                    value.reserve(json.asMembers().size());
                }
                for (const auto &member: json.asMembers()) {
                    auto key = mapKeyFromString<Key>(member.name);
                    if (!key) {
                        throw JsonError("Unknown map key: " + member.name);
                    }
                    Mapped mapped{};
                    detail::populateValue(member.value, mapped);
                    value.emplace(std::move(*key), std::move(mapped));
                }
            } else if constexpr (std::is_same_v<Value, std::nullptr_t>) {
                value = nullptr;
            } else if constexpr (std::is_same_v<Value, bool>) {
                value = json.asBool();
            } else if constexpr (std::is_integral_v<Value> || std::is_floating_point_v<Value>) {
                detail::readNumber(json, value);
            } else if constexpr (std::is_same_v<Value, std::string>) {
                value = std::forward<Json>(json).asString();
            } else if constexpr (std::is_same_v<Value, std::string_view>) {
                static_assert(false, "JsonReader does not support std::string_view targets");
            } else if constexpr (is_json_optional<Value>) {
                if (json.getKind() == JsonKind::Null) {
                    value.reset();
                } else {
                    static_assert(std::is_default_constructible_v<typename Value::value_type>,
                                  "JsonReader requires default-constructible optional values");
                    if (!value) {
                        value.emplace();
                    }
                    detail::populateValue(std::forward<Json>(json), *value);
                }
            } else if constexpr (is_json_array<Value>) {
                if constexpr (is_vector<Value>) {
                    using Element = Value::value_type;
                    static_assert(std::is_default_constructible_v<Element>,
                                  "JsonReader requires default-constructible vector elements");
                    auto &&elements = std::forward<Json>(json).asArray();
                    value.clear();
                    value.reserve(elements.size());
                    for (auto &&element: elements) {
                        Element item{};
                        detail::populateValue(std::forward<Json>(element), item);
                        value.push_back(std::move_if_noexcept(item));
                    }
                } else {
                    auto item = json.asArray().begin();
                    for (auto &element: value) {
                        detail::populateValue(std::forward<Json>(*item), element);
                        ++item;
                    }
                }
            } else if constexpr (std::is_class_v<Value>) {
                using Member = std::conditional_t<
                    std::is_const_v<std::remove_reference_t<Json> >,
                    const JsonMember,
                    JsonMember>;
                std::unordered_map<std::string_view, Member *> members;
                for (auto &member: json.asMembers()) {
                    members.emplace(member.name, &member);
                }
                JsonMetaClass<Value>::forEachMutable(value, [&](const auto &property, auto &field) {
                    auto found = members.find(property.name);
                    if (found != members.end()) {
                        detail::populateValue(std::forward<Json>(found->second->value), field);
                    }
                });
            } else if constexpr (std::is_enum_v<Value>) {
                if (const auto parsed = JsonMetaEnum<Value>::fromString(json.asString())) {
                    value = *parsed;
                } else {
                    throw JsonError("Unknown enum value: " + json.asString());
                }
            } else {
                static_assert(false, "JsonReader: unsupported type");
            }
        }
    }

    template<typename T>
    T fromJson(std::istream &input) {
        static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_array_v<T>,
                      "JsonReader requires a mutable value target (use std::array for root arrays)");
        static_assert(std::is_default_constructible_v<T>, "JsonReader requires a default-constructible target");
        static_assert(std::is_move_constructible_v<T> || std::is_copy_constructible_v<T>,
                      "JsonReader requires a copyable or movable target");

        auto jsonVal = detail::readDocument(input);
        detail::validateJson<T>(jsonVal);
        T result{};
        detail::populateValue(std::move(jsonVal), result);
        if constexpr (std::is_move_constructible_v<T>) {
            return result;
        } else {
            return static_cast<const T &>(result);
        }
    }

    template<typename T>
    void fromJson(std::istream &input, T &result) {
        static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_array_v<T>,
                      "JsonReader requires a mutable value target (use std::array for root arrays)");

        auto jsonVal = detail::readDocument(input);
        detail::validateJson<T>(jsonVal);
        detail::populateValue(std::move(jsonVal), result);
    }

    template<typename T>
    void mergePatch(std::istream &input, T &result) {
        static_assert(!std::is_reference_v<T> && !std::is_const_v<T> && !std::is_array_v<T>,
                      "JsonReader requires a mutable value target (use std::array for root arrays)");

        auto jsonVal = detail::readDocument(input);
        detail::validateJson<T, true>(jsonVal);
        detail::populateValue(std::move(jsonVal), result);
    }
}
