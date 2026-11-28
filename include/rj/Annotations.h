#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <meta>
#include <string_view>
#include <type_traits>

namespace rj {
    struct ignore final {
    };

    struct rename final {
        const char *data;
        size_t size;

        template<size_t N>
        explicit consteval rename(const char (&text)[N])
            : data(std::define_static_string(std::string_view(text, N - 1))),
              size(N - 1) {
            if (text[N - 1] != '\0') {
                throw "rj::rename requires a null-terminated character array";
            }
        }
    };

    struct pattern final {
        const char *data;
        size_t size;

        template<size_t N>
        explicit consteval pattern(const char (&text)[N])
            : data(std::define_static_string(std::string_view(text, N - 1))),
              size(N - 1) {
            if (text[N - 1] != '\0') {
                throw "rj::pattern requires a null-terminated character array";
            }
        }
    };

    namespace detail {
        struct NumberLiteral final {
            enum class Kind : unsigned char {
                Int64,
                UInt64,
                Double
            };

            Kind kind = Kind::Int64;
            std::int64_t signedValue = 0;
            std::uint64_t unsignedValue = 0;
            double doubleValue = 0.0;
        };

        template<typename T>
        consteval NumberLiteral makeNumberBound(const T value) {
            static_assert(std::is_arithmetic_v<T>, "rj::minimum/rj::maximum requires an arithmetic value");
            if constexpr (std::is_same_v<T, bool>) {
                return {
                    .kind = NumberLiteral::Kind::UInt64,
                    .unsignedValue = value ? 1U : 0U
                };
            } else if constexpr (std::is_integral_v<T>) {
                if constexpr (std::is_signed_v<T>) {
                    if constexpr (sizeof(T) > sizeof(std::int64_t)) {
                        if (value < static_cast<T>(std::numeric_limits<std::int64_t>::lowest())
                            || value > static_cast<T>(std::numeric_limits<std::int64_t>::max())) {
                            throw "rj::minimum/rj::maximum exceeds the 64-bit signed range";
                        }
                    }
                    return {
                        .kind = NumberLiteral::Kind::Int64,
                        .signedValue = static_cast<std::int64_t>(value)
                    };
                } else {
                    if constexpr (sizeof(T) > sizeof(std::uint64_t)) {
                        if (value > static_cast<T>(std::numeric_limits<std::uint64_t>::max())) {
                            throw "rj::minimum/rj::maximum exceeds the 64-bit unsigned range";
                        }
                    }
                    return {
                        .kind = NumberLiteral::Kind::UInt64,
                        .unsignedValue = static_cast<std::uint64_t>(value)
                    };
                }
            } else {
                const auto number = static_cast<double>(value);
                if (!std::isfinite(number) || static_cast<T>(number) != value) {
                    throw "rj::minimum/rj::maximum requires a finite double-representable value";
                }
                return {
                    .kind = NumberLiteral::Kind::Double,
                    .doubleValue = number
                };
            }
        }
    }

    struct minimum final {
        detail::NumberLiteral value;

        template<typename T>
            requires std::is_arithmetic_v<T>
        explicit consteval minimum(const T number)
            : value(detail::makeNumberBound(number)) {
        }
    };

    struct maximum final {
        detail::NumberLiteral value;

        template<typename T>
            requires std::is_arithmetic_v<T>
        explicit consteval maximum(const T number)
            : value(detail::makeNumberBound(number)) {
        }
    };

    struct minLength final {
        size_t value;

        template<typename T>
            requires std::is_integral_v<T>
        explicit consteval minLength(const T number)
            : value(static_cast<size_t>(number)) {
            if constexpr (std::is_signed_v<T>) {
                if (number < 0) {
                    throw "ReflectJson: minLength must not be negative";
                }
            }
        }
    };

    struct maxLength final {
        size_t value;

        template<typename T>
            requires std::is_integral_v<T>
        explicit consteval maxLength(const T number)
            : value(static_cast<size_t>(number)) {
            if constexpr (std::is_signed_v<T>) {
                if (number < 0) {
                    throw "ReflectJson: maxLength must not be negative";
                }
            }
        }
    };

    struct minItems final {
        size_t value;

        template<typename T>
            requires std::is_integral_v<T>
        explicit consteval minItems(const T number)
            : value(static_cast<size_t>(number)) {
            if constexpr (std::is_signed_v<T>) {
                if (number < 0) {
                    throw "ReflectJson: minItems must not be negative";
                }
            }
        }
    };

    struct maxItems final {
        size_t value;

        template<typename T>
            requires std::is_integral_v<T>
        explicit consteval maxItems(const T number)
            : value(static_cast<size_t>(number)) {
            if constexpr (std::is_signed_v<T>) {
                if (number < 0) {
                    throw "ReflectJson: maxItems must not be negative";
                }
            }
        }
    };
}
