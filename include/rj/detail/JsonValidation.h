#pragma once

#include <rj/Annotations.h>
#include <rj/JsonAdapter.h>
#include <rj/detail/ContainerTraits.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <meta>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace rj::detail {
    template<typename T>
    constexpr int compareValues(const T lhs, const T rhs) noexcept {
        return lhs < rhs ? -1 : rhs < lhs ? 1 : 0;
    }

    template<typename LhsType>
        requires std::is_same_v<LhsType, std::int64_t>
                 || std::is_same_v<LhsType, std::uint64_t>
                 || std::is_same_v<LhsType, std::double_t>
    constexpr int compareNumber(const LhsType &lhs, const NumberLiteral &rhs) noexcept {
        switch (rhs.kind) {
            case NumberLiteral::Kind::Int64:
                if constexpr (std::is_same_v<LhsType, std::uint64_t>) {
                    if (rhs.signedValue < 0) {
                        return 1;
                    }
                }
                return compareValues(static_cast<std::common_type_t<LhsType, std::int64_t>>(lhs),
                                     static_cast<std::common_type_t<LhsType, std::int64_t>>(rhs.signedValue));
            case NumberLiteral::Kind::UInt64:
                if constexpr (std::is_same_v<LhsType, std::int64_t>) {
                    if (lhs < 0) {
                        return -1;
                    }
                }
                return compareValues(static_cast<std::common_type_t<LhsType, std::uint64_t>>(lhs),
                                     static_cast<std::common_type_t<LhsType, std::uint64_t>>(rhs.unsignedValue));
            case NumberLiteral::Kind::Double:
                return compareValues(static_cast<long double>(lhs), static_cast<long double>(rhs.doubleValue));
        }
        return 0;
    }

    constexpr int compareNumber(const NumberLiteral &lhs, const NumberLiteral &rhs) noexcept {
        switch (lhs.kind) {
            case NumberLiteral::Kind::Int64:
                return compareNumber(lhs.signedValue, rhs);
            case NumberLiteral::Kind::UInt64:
                return compareNumber(lhs.unsignedValue, rhs);
            case NumberLiteral::Kind::Double:
                return compareNumber(lhs.doubleValue, rhs);
        }
        return 0;
    }

    struct JsonConstraints final {
        std::optional<NumberLiteral> minimum;
        std::optional<NumberLiteral> maximum;
        std::optional<std::size_t> minLength;
        std::optional<std::size_t> maxLength;
        std::optional<std::string_view> pattern;
        std::optional<std::size_t> minItems;
        std::optional<std::size_t> maxItems;
        std::size_t valueDepth = 0;
        std::string_view error{};
    };

    struct ValueTypeInfo final {
        bool isNumber = false;
        bool isString = false;
        std::size_t depth = 0;
    };

    template<typename T, std::size_t Depth = 0>
    consteval ValueTypeInfo analyzeWireValueType() {
        using Value = std::remove_cvref_t<T>;
        static_assert(Depth < 32, "JsonAdapter cycle detected");
        if constexpr (is_json_adapted<Value>) {
            return analyzeWireValueType<typename JsonAdapter<Value>::Value, Depth + 1>();
        } else if constexpr (is_json_optional<Value>) {
            return analyzeWireValueType<typename Value::value_type, Depth>();
        } else if constexpr (std::is_array_v<Value>) {
            auto result = analyzeWireValueType<std::remove_extent_t<Value>, Depth>();
            ++result.depth;
            return result;
        } else if constexpr (is_json_array<Value>) {
            auto result = analyzeWireValueType<typename Value::value_type, Depth>();
            ++result.depth;
            return result;
        } else {
            return {
                .isNumber = std::is_arithmetic_v<Value> && !std::is_same_v<Value, bool>,
                .isString = std::is_same_v<Value, std::string> || std::is_same_v<Value, std::string_view>,
                .depth = 0
            };
        }
    }

    template<typename T, std::size_t Depth = 0>
    consteval bool isOuterArrayAfterAdapter() {
        using Value = std::remove_cvref_t<T>;
        static_assert(Depth < 32, "JsonAdapter cycle detected");
        if constexpr (is_json_adapted<Value>) {
            return isOuterArrayAfterAdapter<typename JsonAdapter<Value>::Value, Depth + 1>();
        } else if constexpr (is_json_optional<Value>) {
            return isOuterArrayAfterAdapter<typename Value::value_type, Depth>();
        } else {
            return is_json_array<Value>;
        }
    }

    template<typename Annotation>
    consteval std::optional<Annotation> readAnnotation(const std::meta::info field,
                                                       std::string_view &error,
                                                       const std::string_view duplicateMessage) {
        const auto annotations = std::meta::annotations_of_with_type(field, ^^Annotation);
        if (annotations.size() > 1) {
            error = duplicateMessage;
            return std::nullopt;
        }
        if (annotations.empty()) {
            return std::nullopt;
        }
        return std::meta::extract<Annotation>(annotations.front());
    }

    template<typename Annotation>
    consteval bool hasAnnotation(const std::meta::info field) {
        return !std::meta::annotations_of_with_type(field, ^^Annotation).empty();
    }

    constexpr bool decodeUtf8(const std::string_view text,
                              std::size_t &offset,
                              char32_t &codePoint) noexcept {
        if (offset >= text.size()) {
            return false;
        }
        const auto first = static_cast<unsigned char>(text[offset]);
        if (first < 0x80U) {
            codePoint = first;
            ++offset;
            return true;
        }

        std::size_t length;
        char32_t value;
        if ((first & 0xE0U) == 0xC0U) {
            length = 2;
            value = first & 0x1FU;
        } else if ((first & 0xF0U) == 0xE0U) {
            length = 3;
            value = first & 0x0FU;
        } else if ((first & 0xF8U) == 0xF0U) {
            length = 4;
            value = first & 0x07U;
        } else {
            return false;
        }
        if (offset + length > text.size()) {
            return false;
        }
        for (std::size_t index = 1; index < length; ++index) {
            const auto continuation = static_cast<unsigned char>(text[offset + index]);
            if ((continuation & 0xC0U) != 0x80U) {
                return false;
            }
            value = (value << 6U) | (continuation & 0x3FU);
        }
        if ((length == 2 && value < 0x80U)
            || (length == 3 && value < 0x800U)
            || (length == 4 && value < 0x10000U)) {
            return false;
        }
        if (value > 0x10FFFFU || (value >= 0xD800U && value <= 0xDFFFU)) {
            return false;
        }
        codePoint = value;
        offset += length;
        return true;
    }

    consteval bool isValidUtf8(const std::string_view text) {
        std::size_t offset = 0;
        char32_t codePoint = 0;
        while (offset < text.size()) {
            if (!decodeUtf8(text, offset, codePoint)) {
                return false;
            }
        }
        return true;
    }

    class EcmaPatternValidator final {
    public:
        consteval explicit EcmaPatternValidator(const std::string_view text) : text(text) {
        }

        consteval bool validate() {
            if (!isValidUtf8(text) || !parseDisjunction()) {
                return false;
            }
            return position == text.size();
        }

    private:
        struct ClassAtom final {
            bool single = false;
            char32_t value = 0;
        };

        std::string_view text;
        std::size_t position = 0;
        std::size_t groups = 0;

        [[nodiscard]] consteval bool atEnd(const std::size_t offset = 0) const noexcept {
            return position + offset >= text.size();
        }

        [[nodiscard]] consteval char peek(const std::size_t offset = 0) const noexcept {
            return atEnd(offset) ? '\0' : text[position + offset];
        }

        consteval bool consume(const char value) noexcept {
            if (atEnd() || peek() != value) {
                return false;
            }
            ++position;
            return true;
        }

        static consteval bool isDigit(const char value) noexcept {
            return value >= '0' && value <= '9';
        }

        static consteval bool isAlpha(const char value) noexcept {
            return (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z');
        }

        static consteval bool isHex(const char value) noexcept {
            return isDigit(value)
                   || (value >= 'A' && value <= 'F')
                   || (value >= 'a' && value <= 'f');
        }

        static consteval std::uint32_t hexValue(const char value) noexcept {
            if (value >= '0' && value <= '9') {
                return static_cast<std::uint32_t>(value - '0');
            }
            if (value >= 'A' && value <= 'F') {
                return static_cast<std::uint32_t>(value - 'A' + 10);
            }
            return static_cast<std::uint32_t>(value - 'a' + 10);
        }

        consteval bool parseHex(const std::size_t count, char32_t &value) noexcept {
            value = 0;
            for (std::size_t index = 0; index < count; ++index) {
                if (atEnd() || !isHex(peek())) {
                    return false;
                }
                value = (value << 4U) | hexValue(peek());
                ++position;
            }
            return true;
        }

        consteval bool parseDecimal(std::size_t &value) noexcept {
            if (!isDigit(peek())) {
                return false;
            }
            value = 0;
            while (!atEnd() && isDigit(peek())) {
                const auto digit = static_cast<std::size_t>(peek() - '0');
                if (value > (std::numeric_limits<std::size_t>::max() - digit) / 10) {
                    return false;
                }
                value = value * 10 + digit;
                ++position;
            }
            return true;
        }

        static consteval bool isEscapedPunctuation(const char value) noexcept {
            switch (value) {
                case '^':
                case '$':
                case '\\':
                case '.':
                case '*':
                case '+':
                case '?':
                case '(':
                case ')':
                case '[':
                case ']':
                case '{':
                case '}':
                case '|':
                case '/':
                case '-':
                    return true;
                default:
                    return false;
            }
        }

        consteval bool parseDisjunction() {
            while (true) {
                if (!parseAlternative()) {
                    return false;
                }
                if (!consume('|')) {
                    return true;
                }
            }
        }

        consteval bool parseAlternative() {
            while (!atEnd() && peek() != '|' && peek() != ')') {
                if (!parseTerm()) {
                    return false;
                }
            }
            return true;
        }

        consteval bool parseTerm() {
            if (consume('^') || consume('$')) {
                return true;
            }
            if (peek() == '\\' && (peek(1) == 'b' || peek(1) == 'B')) {
                position += 2;
                return true;
            }
            if (peek() == '(' && peek(1) == '?'
                && (peek(2) == '=' || peek(2) == '!')) {
                position += 3;
                if (!parseDisjunction()) {
                    return false;
                }
                return consume(')');
            }
            if (!parseAtom()) {
                return false;
            }
            return parseQuantifier();
        }

        consteval bool parseAtom() {
            const char value = peek();
            if (value == '(') {
                ++position;
                if (peek() == '?') {
                    if (peek(1) == ':') {
                        position += 2;
                        if (!parseDisjunction()) {
                            return false;
                        }
                        return consume(')');
                    }
                    return false;
                }
                if (!parseDisjunction() || !consume(')')) {
                    return false;
                }
                ++groups;
                return true;
            }
            if (value == '[') {
                return parseCharacterClass();
            }
            if (value == '.') {
                ++position;
                return true;
            }
            if (value == '\\') {
                bool assertion = false;
                if (!parseEscape(assertion)) {
                    return false;
                }
                return !assertion;
            }
            if (value == ')'
                || value == '|'
                || value == '*'
                || value == '+'
                || value == '?'
                || value == '{'
                || value == '}'
                || value == ']'
                || value == '^'
                || value == '$') {
                return false;
            }
            std::size_t offset = position;
            if (char32_t codePoint = 0; !decodeUtf8(text, offset, codePoint)) {
                return false;
            }
            position = offset;
            return true;
        }

        consteval bool parseQuantifier() {
            const char value = peek();
            if (value == '*' || value == '+' || value == '?') {
                ++position;
                if (peek() == '?') {
                    ++position;
                }
                return true;
            }
            if (value == '{') {
                return parseBraceQuantifier();
            }
            return true;
        }

        consteval bool parseBraceQuantifier() {
            ++position;
            std::size_t minimum = 0;
            if (!parseDecimal(minimum)) {
                return false;
            }
            std::size_t maximum = minimum;
            bool hasMaximum = true;
            if (consume(',')) {
                if (isDigit(peek())) {
                    if (!parseDecimal(maximum)) {
                        return false;
                    }
                } else {
                    hasMaximum = false;
                }
            }
            if (!consume('}')) {
                return false;
            }
            if (hasMaximum && minimum > maximum) {
                return false;
            }
            if (peek() == '?') {
                ++position;
            }
            return true;
        }

        consteval bool parseCharacterClass() {
            ++position;
            if (peek() == '^') {
                ++position;
            }
            if (peek() == ']') {
                ++position;
                return true;
            }
            while (!atEnd()) {
                if (peek() == ']') {
                    ++position;
                    return true;
                }
                ClassAtom start;
                if (!parseClassAtom(start)) {
                    return false;
                }
                if (peek() == '-' && !atEnd(1) && peek(1) != ']') {
                    ++position;
                    ClassAtom end;
                    if (!parseClassAtom(end)) {
                        return false;
                    }
                    if (!start.single || !end.single || start.value > end.value) {
                        return false;
                    }
                }
            }
            return false;
        }

        consteval bool parseClassAtom(ClassAtom &atom) {
            if (atEnd()) {
                return false;
            }
            if (peek() == '\\') {
                return parseClassEscape(atom);
            }
            if (peek() == '[') {
                ++position;
                atom = {.single = true, .value = '['};
                return true;
            }
            std::size_t offset = position;
            char32_t codePoint = 0;
            if (!decodeUtf8(text, offset, codePoint)) {
                return false;
            }
            position = offset;
            atom = {.single = true, .value = codePoint};
            return true;
        }

        consteval bool parseClassEscape(ClassAtom &atom) {
            ++position;
            if (atEnd()) {
                return false;
            }
            switch (const char value = peek()) {
                case 'd':
                case 'D':
                case 's':
                case 'S':
                case 'w':
                case 'W':
                    ++position;
                    atom = {.single = false, .value = 0};
                    return true;
                case 'b':
                    ++position;
                    atom = {.single = true, .value = 0x08};
                    return true;
                case 'B':
                    return false;
                case 'n':
                    ++position;
                    atom = {.single = true, .value = 0x0A};
                    return true;
                case 'r':
                    ++position;
                    atom = {.single = true, .value = 0x0D};
                    return true;
                case 't':
                    ++position;
                    atom = {.single = true, .value = 0x09};
                    return true;
                case 'v':
                    ++position;
                    atom = {.single = true, .value = 0x0B};
                    return true;
                case 'f':
                    ++position;
                    atom = {.single = true, .value = 0x0C};
                    return true;
                case '0':
                    ++position;
                    if (isDigit(peek())) {
                        return false;
                    }
                    atom = {.single = true, .value = 0};
                    return true;
                case 'x': {
                    ++position;
                    char32_t codePoint = 0;
                    if (!parseHex(2, codePoint)) {
                        return false;
                    }
                    atom = {.single = true, .value = codePoint};
                    return true;
                }
                case 'u': {
                    ++position;
                    char32_t codePoint = 0;
                    if (!parseHex(4, codePoint)) {
                        return false;
                    }
                    atom = {.single = true, .value = codePoint};
                    return true;
                }
                case 'c': {
                    ++position;
                    if (!isAlpha(peek())) {
                        return false;
                    }
                    const auto letter = static_cast<unsigned char>(peek());
                    ++position;
                    atom = {.single = true, .value = letter % 32U};
                    return true;
                }
                default:
                    if (isEscapedPunctuation(value)) {
                        ++position;
                        atom = {.single = true, .value = static_cast<unsigned char>(value)};
                        return true;
                    }
                    return false;
            }
        }

        consteval bool parseEscape(bool &assertion) {
            assertion = false;
            if (!consume('\\') || atEnd()) {
                return false;
            }
            switch (const char value = peek()) {
                case 'b':
                case 'B':
                    ++position;
                    assertion = true;
                    return true;
                case 'd':
                case 'D':
                case 's':
                case 'S':
                case 'w':
                case 'W':
                case 'n':
                case 'r':
                case 't':
                case 'v':
                case 'f':
                    ++position;
                    return true;
                case '0':
                    ++position;
                    return !isDigit(peek());
                case 'x': {
                    ++position;
                    char32_t codePoint = 0;
                    return parseHex(2, codePoint);
                }
                case 'u': {
                    ++position;
                    char32_t codePoint = 0;
                    return parseHex(4, codePoint);
                }
                case 'c':
                    ++position;
                    if (!isAlpha(peek())) {
                        return false;
                    }
                    ++position;
                    return true;
                default:
                    if (value >= '1' && value <= '9') {
                        const auto group = static_cast<std::size_t>(value - '0');
                        ++position;
                        if (group > groups || isDigit(peek())) {
                            return false;
                        }
                        return true;
                    }
                    if (isEscapedPunctuation(value)) {
                        ++position;
                        return true;
                    }
                    return false;
            }
        }
    };

    consteval bool isValidEcmaPattern(const std::string_view pattern) {
        EcmaPatternValidator validator(pattern);
        return validator.validate();
    }

    consteval JsonConstraints readJsonConstraints(const std::meta::info field) {
        JsonConstraints result{};
        const bool hasMinimum = hasAnnotation<minimum>(field);
        const bool hasMaximum = hasAnnotation<maximum>(field);
        const bool hasMinLength = hasAnnotation<minLength>(field);
        const bool hasMaxLength = hasAnnotation<maxLength>(field);
        const bool hasMinItems = hasAnnotation<minItems>(field);
        const bool hasMaxItems = hasAnnotation<maxItems>(field);
        const bool hasPattern = hasAnnotation<pattern>(field);

        if (!hasMinimum && !hasMaximum
            && !hasMinLength && !hasMaxLength
            && !hasMinItems && !hasMaxItems
            && !hasPattern) {
            return result;
        }
        if (hasAnnotation<ignore>(field)) {
            result.error = "ReflectJson: ignore and validation annotations cannot be combined";
            return result;
        }

        if (hasMinimum) {
            const auto annotation =
                    readAnnotation<minimum>(field,
                                            result.error,
                                            "ReflectJson: multiple minimum annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.minimum = annotation->value;
        }
        if (hasMaximum) {
            const auto annotation =
                    readAnnotation<maximum>(field,
                                            result.error,
                                            "ReflectJson: multiple maximum annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.maximum = annotation->value;
        }
        if (hasMinLength) {
            const auto annotation =
                    readAnnotation<minLength>(field,
                                              result.error,
                                              "ReflectJson: multiple minLength annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.minLength = annotation->value;
        }
        if (hasMaxLength) {
            const auto annotation =
                    readAnnotation<maxLength>(field,
                                              result.error,
                                              "ReflectJson: multiple maxLength annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.maxLength = annotation->value;
        }
        if (hasPattern) {
            const auto annotation =
                    readAnnotation<pattern>(field,
                                            result.error,
                                            "ReflectJson: multiple pattern annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            const std::string_view text(annotation->data, annotation->size);
            if (!isValidEcmaPattern(text)) {
                result.error = "ReflectJson: invalid pattern";
                return result;
            }
            result.pattern = text;
        }
        if (hasMinItems) {
            const auto annotation =
                    readAnnotation<minItems>(field,
                                             result.error,
                                             "ReflectJson: multiple minItems annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.minItems = annotation->value;
        }
        if (hasMaxItems) {
            const auto annotation =
                    readAnnotation<maxItems>(field,
                                             result.error,
                                             "ReflectJson: multiple maxItems annotations are not allowed");
            if (!result.error.empty()) {
                return result;
            }
            result.maxItems = annotation->value;
        }

        if (result.minimum && result.maximum && compareNumber(*result.minimum, *result.maximum) > 0) {
            result.error = "ReflectJson: minimum must not exceed maximum";
        } else if (result.minLength && result.maxLength && *result.minLength > *result.maxLength) {
            result.error = "ReflectJson: minLength must not exceed maxLength";
        } else if (result.minItems && result.maxItems && *result.minItems > *result.maxItems) {
            result.error = "ReflectJson: minItems must not exceed maxItems";
        }
        return result;
    }

    template<typename Field>
    consteval JsonConstraints jsonConstraintsOf(const std::meta::info field) {
        auto result = readJsonConstraints(field);
        if (!result.error.empty()) {
            return result;
        }

        const bool hasValue = result.minimum
                              || result.maximum
                              || result.minLength
                              || result.maxLength
                              || result.pattern;
        if (!hasValue && !result.minItems && !result.maxItems) {
            return result;
        }

        const auto valueType = analyzeWireValueType<Field>();
        if ((result.minimum || result.maximum) && !valueType.isNumber) {
            result.error = result.minimum
                               ? "ReflectJson: minimum requires a numeric field"
                               : "ReflectJson: maximum requires a numeric field";
            return result;
        }
        if ((result.minLength || result.maxLength || result.pattern) && !valueType.isString) {
            result.error = result.minLength
                               ? "ReflectJson: minLength requires a string field"
                               : result.maxLength
                                     ? "ReflectJson: maxLength requires a string field"
                                     : "ReflectJson: pattern requires a string field";
            return result;
        }
        if ((result.minItems || result.maxItems) && !isOuterArrayAfterAdapter<Field>()) {
            result.error = result.minItems
                               ? "ReflectJson: minItems requires an array field"
                               : "ReflectJson: maxItems requires an array field";
            return result;
        }
        if (hasValue) {
            result.valueDepth = valueType.depth;
        }
        return result;
    }

    inline std::size_t codePointCount(const std::string_view text) noexcept {
        std::size_t count = 0;
        for (const unsigned char byte: text) {
            if ((byte & 0xC0U) != 0x80U) {
                ++count;
            }
        }
        return count;
    }
}
