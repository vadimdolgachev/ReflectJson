#pragma once

#include <type_traits>

namespace rj {
    template<typename>
    struct JsonAdapter {
        static constexpr bool enabled = false;
    };

    namespace detail {
        template<typename T>
        inline constexpr bool is_json_adapted = JsonAdapter<std::remove_cvref_t<T> >::enabled;

        template<typename T, bool = is_json_adapted<T> >
        struct JsonWire {
            using Type = std::remove_cvref_t<T>;
        };

        template<typename T>
        struct JsonWire<T, true> {
            using Type = JsonAdapter<std::remove_cvref_t<T> >::Value;
        };

        template<typename T>
        using JsonWireType = JsonWire<T>::Type;
    }
}
