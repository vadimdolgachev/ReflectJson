#include <rj/JsonReader.h>
#include <rj/JsonSchema.h>
#include <rj/JsonWriter.h>

#include <array>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace {
    size_t checks = 0;

    void require(const bool condition, const char *message) {
        ++checks;
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    template<typename T>
    T read(const std::string_view text) {
        std::istringstream input{std::string(text)};
        return rj::fromJson<T>(input);
    }

    template<typename Function>
    void rejectsJson(Function &&function, const std::string_view message) {
        try {
            function();
        } catch (const rj::JsonError &error) {
            require(std::string_view(error.what()) == message, "Unexpected adapter diagnostic");
            return;
        }
        throw std::runtime_error("Expected adapter rejection");
    }

    template<typename T>
    void rejectsRead(const std::string_view text, const std::string_view message) {
        rejectsJson([&] { static_cast<void>(read<T>(text)); }, message);
    }
}

    struct UserId {
        int value = 0;
    };

    template<>
    struct rj::JsonAdapter<UserId> {
        static constexpr bool enabled = true;
        using Value = int;

        static Value toJson(const UserId &value) {
            return value.value;
        }

        static UserId fromJson(const Value &value) {
            return {value};
        }
    };

    struct Date {
        std::string value;
    };

    template<>
    struct rj::JsonAdapter<Date> {
        static constexpr bool enabled = true;
        using Value = std::string;

        static Value toJson(const Date &value) {
            return value.value;
        }

        static Date fromJson(const Value &value) {
            return {value};
        }
    };

    struct Port {
        int value = 0;
    };

    template<>
    struct rj::JsonAdapter<Port> {
        static constexpr bool enabled = true;
        using Value = int;

        static Value toJson(const Port &value) {
            return value.value;
        }

        static Port fromJson(const Value &value) {
            return {value};
        }

        static void validate(const Value &value) {
            if (value < 0 || value > 65535) {
                throw rj::JsonError("port out of range");
            }
        }
    };

    template<>
    struct rj::JsonAdapter<std::filesystem::path> {
        static constexpr bool enabled = true;
        using Value = std::string;

        static Value toJson(const std::filesystem::path &value) {
            return value.native_encoded_string();
        }

        static std::filesystem::path fromJson(const Value &value) {
            return std::filesystem::path(value);
        }
    };

    enum class MapKey {
        First [[= rj::rename{"first"}]],
        Second [[= rj::rename{"second"}]]
    };

    struct StrongHolder {
        [[= rj::minimum{0}]]
        UserId id;

        [[= rj::pattern{R"(^\d{4}-\d{2}-\d{2}$)"}]]
        Date born;
    };

    struct CollectionHolder {
        std::vector<UserId> ids;
        std::optional<Date> date;
    };

    struct MapHolder {
        std::map<std::string, UserId> values;
        std::unordered_map<MapKey, Date> dates;
    };

    struct VariantHolder {
        std::variant<int, Date> value;
        std::variant<std::monostate, std::string> maybe;
    };

    struct PortHolder {
        Port port;
    };

    struct PathHolder {
        std::filesystem::path path;
    };

namespace {
    void checkAdapters() {
        require(read<UserId>("1").value == 1, "Root adapter read");
        require(rj::toJson(UserId{2}, 0) == "2", "Root adapter write");
        require(rj::schema<UserId>(0) == R"({"type":"integer"})", "Root adapter schema");

        const auto strong = read<StrongHolder>(R"({"id":1,"born":"2020-01-02"})");
        require(strong.id.value == 1 && strong.born.value == "2020-01-02", "Adapter round trip");
        require(rj::toJson(strong, 0) == R"({"id":1,"born":"2020-01-02"})",
                "Adapter writer output");
        require(rj::schema<StrongHolder>(0)
                == R"({"type":"object","properties":{"id":{"type":"integer","minimum":0},"born":{"type":"string","pattern":"^\\d{4}-\\d{2}-\\d{2}$"}},"required":["id","born"]})",
                "Adapter schema uses the wire type");

        rejectsRead<StrongHolder>(R"({"id":-1,"born":"2020-01-02"})",
                                  "Field 'id' is below minimum");
        rejectsRead<StrongHolder>(R"({"id":1,"born":"2020/01/02"})",
                                  "Field 'born' does not match pattern");

        const auto collection = read<CollectionHolder>(
            R"({"ids":[1,2],"date":null})");
        require(collection.ids.size() == 2 && !collection.date,
                "Adapters in containers and optionals");
        require(rj::toJson(collection, 0) == R"({"ids":[1,2],"date":null})",
                "Container adapter writer output");

        StrongHolder target{};
        std::istringstream update(R"({"id":2,"born":"2021-02-03"})");
        rj::fromJson(update, target);
        require(target.id.value == 2 && target.born.value == "2021-02-03", "Adapter update");
        std::istringstream patch(R"({"born":"2022-03-04"})");
        rj::mergePatch(patch, target);
        require(target.id.value == 2 && target.born.value == "2022-03-04",
                "Adapter merge patch");

        const auto port = read<PortHolder>(R"({"port":80})");
        require(port.port.value == 80, "Adapter validate hook accepts a valid value");
        rejectsRead<PortHolder>(R"({"port":70000})", "port out of range");
    }

    void checkMaps() {
        const auto holder = read<MapHolder>(
            R"({"values":{"alice":1},"dates":{"first":"2020-01-02"}})");
        require(holder.values.at("alice").value == 1, "String map key with adapter value");
        require(holder.dates.at(MapKey::First).value == "2020-01-02", "Enum map key with adapter value");
        require(rj::toJson(holder, 0)
                == R"({"values":{"alice":1},"dates":{"first":"2020-01-02"}})",
                "Map writer output");

        rejectsRead<MapHolder>(
            R"({"values":{"alice":1},"dates":{"third":"2020-01-02"}})",
            "Unknown map key: third");

        require(rj::schema<MapHolder>(0)
                == R"({"type":"object","properties":{"values":{"type":"object","additionalProperties":{"type":"integer"}},"dates":{"type":"object","additionalProperties":{"type":"string"}}},"required":["values","dates"]})",
                "Map schema uses outer objects and value schemas");
    }

    void checkVariants() {
        const auto holder = read<VariantHolder>(
            R"({"value":{"index":1,"value":"2020-01-02"},"maybe":{"index":0,"value":null}})");
        require(std::holds_alternative<Date>(holder.value)
                && std::get<Date>(holder.value).value == "2020-01-02",
                "Variant string alternative");
        require(std::holds_alternative<std::monostate>(holder.maybe), "Variant monostate");
        require(rj::toJson(holder, 0)
                == R"({"value":{"index":1,"value":"2020-01-02"},"maybe":{"index":0,"value":null}})",
                "Variant writer output");
        require(rj::schema<VariantHolder>(0)
                == R"({"type":"object","properties":{"value":{"type":"object","oneOf":[{"type":"object","properties":{"index":{"const":0},"value":{"type":"integer"}},"required":["index","value"]},{"type":"object","properties":{"index":{"const":1},"value":{"type":"string"}},"required":["index","value"]}]},"maybe":{"type":"object","oneOf":[{"type":"object","properties":{"index":{"const":0},"value":{"type":"null"}},"required":["index","value"]},{"type":"object","properties":{"index":{"const":1},"value":{"type":"string"}},"required":["index","value"]}]}},"required":["value","maybe"]})",
                "Variant schema oneOf");

        const auto integer = read<VariantHolder>(
            R"({"value":{"index":0,"value":7},"maybe":{"index":1,"value":"x"}})");
        require(std::get<int>(integer.value) == 7, "Variant integer alternative");
        require(std::get<std::string>(integer.maybe) == "x", "Variant optional string alternative");

        rejectsRead<VariantHolder>(
            R"({"value":{"index":2,"value":7},"maybe":{"index":0,"value":null}})",
            "Variant index out of range");
        rejectsRead<VariantHolder>(
            R"({"value":{"index":0},"maybe":{"index":0,"value":null}})",
            "Missing required field: value");
        rejectsRead<VariantHolder>(
            R"({"value":{"index":0,"value":7,"extra":1},"maybe":{"index":0,"value":null}})",
            "Unknown field: extra");
        rejectsRead<VariantHolder>(
            R"({"value":{"index":0,"value":"wrong"},"maybe":{"index":0,"value":null}})",
            "Expected number");
    }

    void checkPathAdapter() {
        PathHolder holder{"/tmp/opencode/file.txt"};
        require(rj::toJson(holder, 0) == R"({"path":"/tmp/opencode/file.txt"})",
                "filesystem::path adapter output");
        const auto decoded = read<PathHolder>(R"({"path":"/tmp/opencode/file.txt"})");
        require(decoded.path == std::filesystem::path("/tmp/opencode/file.txt"),
                "filesystem::path adapter input");
        require(rj::schema<PathHolder>(0)
                == R"({"type":"object","properties":{"path":{"type":"string"}},"required":["path"]})",
                "filesystem::path adapter schema");
    }
}

int main() {
    try {
        checkAdapters();
        checkMaps();
        checkVariants();
        checkPathAdapter();
        std::cout << "Adapter checks passed: " << checks << '\n';
    } catch (const std::exception &error) {
        std::cerr << "Adapter failure after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
