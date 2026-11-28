#pragma once

#include <rj/detail/JsonSchema.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace rj::detail {
    template<typename Key>
    std::string mapKeyToString(const Key &key) {
        using MapKey = std::remove_cvref_t<Key>;
        if constexpr (std::is_same_v<MapKey, std::string>) {
            return key;
        } else {
            if (const auto name = JsonMetaEnum<MapKey>::toString(key)) {
                return std::string(*name);
            }
            throw std::domain_error("JsonWriter: map key has no JSON name");
        }
    }

    template<typename Key>
    std::optional<Key> mapKeyFromString(const std::string_view key) {
        using MapKey = std::remove_cvref_t<Key>;
        if constexpr (std::is_same_v<MapKey, std::string>) {
            return std::string(key);
        } else {
            return JsonMetaEnum<MapKey>::fromString(key);
        }
    }
}
