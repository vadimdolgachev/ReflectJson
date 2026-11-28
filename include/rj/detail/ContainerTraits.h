#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <variant>
#include <vector>

namespace rj {
    template<typename T>
    inline constexpr bool is_json_optional = false;

    template<typename T>
    inline constexpr bool is_json_optional<std::optional<T> > = true;

    template<typename T>
    inline constexpr bool is_json_array = std::is_array_v<T>;

    template<typename T, size_t N>
    inline constexpr bool is_json_array<std::array<T, N> > = true;

    template<typename T, typename Allocator>
    inline constexpr bool is_json_array<std::vector<T, Allocator> > = true;

    template<typename T>
    inline constexpr bool is_json_map = false;

    template<typename Key, typename Value, typename Compare, typename Allocator>
    inline constexpr bool is_json_map<std::map<Key, Value, Compare, Allocator> > = true;

    template<typename T>
    inline constexpr bool is_json_unordered_map = false;

    template<typename Key, typename Value, typename Hash, typename Equal, typename Allocator>
    inline constexpr bool is_json_unordered_map<std::unordered_map<Key, Value, Hash, Equal, Allocator> > = true;

    template<typename T>
    inline constexpr bool is_json_variant = false;

    template<typename... Types>
    inline constexpr bool is_json_variant<std::variant<Types...> > = true;

    namespace detail {
        template<typename Key>
        inline constexpr bool is_json_map_key = std::is_same_v<std::remove_cvref_t<Key>, std::string>
                                                || std::is_enum_v<std::remove_cvref_t<Key> >;

        template<typename T>
        inline constexpr bool is_vector = false;

        template<typename T, typename Allocator>
        inline constexpr bool is_vector<std::vector<T, Allocator> > = true;
    }
}
