#pragma once

#include <rj/JsonAdapter.h>
#include <rj/JsonWriter.h>
#include <rj/detail/JsonValidation.h>

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

namespace rj {
    namespace detail {
        inline void writeSchemaType(JsonWriter &writer, std::string_view type, const bool nullable) {
            if (!nullable || type == "null") {
                writer.write("type", type);
                return;
            }
            writer.beginArray("type");
            writer.write(type);
            writer.write(std::string_view("null"));
            writer.endArray();
        }

        inline void writeNumberBound(JsonWriter &writer,
                                     std::string_view name,
                                     const NumberLiteral &bound) {
            switch (bound.kind) {
                case NumberLiteral::Kind::Int64:
                    writer.write(name, bound.signedValue);
                    break;
                case NumberLiteral::Kind::UInt64:
                    writer.write(name, bound.unsignedValue);
                    break;
                case NumberLiteral::Kind::Double:
                    writer.write(name, bound.doubleValue);
                    break;
            }
        }

        inline void writeValueConstraints(JsonWriter &writer, const JsonConstraints &constraints) {
            if (constraints.minimum) {
                writeNumberBound(writer, "minimum", *constraints.minimum);
            }
            if (constraints.maximum) {
                writeNumberBound(writer, "maximum", *constraints.maximum);
            }
            if (constraints.minLength) {
                writer.write("minLength", *constraints.minLength);
            }
            if (constraints.maxLength) {
                writer.write("maxLength", *constraints.maxLength);
            }
            if (constraints.pattern) {
                writer.write("pattern", *constraints.pattern);
            }
        }

        inline void writeContainerConstraints(JsonWriter &writer, const JsonConstraints &constraints) {
            if (constraints.minItems) {
                writer.write("minItems", *constraints.minItems);
            }
            if (constraints.maxItems) {
                writer.write("maxItems", *constraints.maxItems);
            }
        }

        template<typename Variant, std::size_t Index = 0>
        void writeVariantAlternatives(JsonWriter &writer);

        template<typename T>
        void writeSchemaBody(JsonWriter &writer,
                             const bool nullable = false,
                             const JsonConstraints *constraints = nullptr,
                             const std::size_t depth = 0) {
            using Value = std::remove_cvref_t<T>;
            if constexpr (detail::is_json_adapted<Value>) {
                writeSchemaBody<JsonWireType<Value> >(writer, nullable, constraints, depth);
            } else if constexpr (std::is_same_v<Value, std::monostate>) {
                writeSchemaType(writer, "null", nullable);
            } else if constexpr (is_json_variant<Value>) {
                writeSchemaType(writer, "object", nullable);
                writer.beginArray("oneOf");
                writeVariantAlternatives<Value>(writer);
                writer.endArray();
            } else if constexpr (is_json_map<Value> || is_json_unordered_map<Value>) {
                using Key = Value::key_type;
                static_assert(detail::is_json_map_key<Key>, "JsonSchema: unsupported map key type");
                writeSchemaType(writer, "object", nullable);
                writer.beginObject("additionalProperties");
                writeSchemaBody<typename Value::mapped_type>(writer);
                writer.endObject();
            } else if constexpr (is_json_optional<Value>) {
                writeSchemaBody<typename Value::value_type>(writer, true, constraints, depth);
            } else if constexpr (std::is_same_v<Value, std::nullptr_t>) {
                writeSchemaType(writer, "null", nullable);
            } else if constexpr (std::is_same_v<Value, bool>) {
                writeSchemaType(writer, "boolean", nullable);
            } else if constexpr (std::is_integral_v<Value>) {
                writeSchemaType(writer, "integer", nullable);
                if (constraints != nullptr && constraints->valueDepth == depth) {
                    writeValueConstraints(writer, *constraints);
                }
            } else if constexpr (std::is_floating_point_v<Value>) {
                writeSchemaType(writer, "number", nullable);
                if (constraints != nullptr && constraints->valueDepth == depth) {
                    writeValueConstraints(writer, *constraints);
                }
            } else if constexpr (std::is_same_v<Value, std::string>
                                 || std::is_same_v<Value, std::string_view>) {
                writeSchemaType(writer, "string", nullable);
                if (constraints != nullptr && constraints->valueDepth == depth) {
                    writeValueConstraints(writer, *constraints);
                }
            } else if constexpr (is_json_array<Value>) {
                writeSchemaType(writer, "array", nullable);
                writer.beginObject("items");
                if constexpr (std::is_array_v<Value>) {
                    writeSchemaBody<std::remove_extent_t<Value> >(writer, false, constraints, depth + 1);
                } else {
                    writeSchemaBody<typename Value::value_type>(writer, false, constraints, depth + 1);
                }
                writer.endObject();
                if (depth == 0 && constraints != nullptr) {
                    writeContainerConstraints(writer, *constraints);
                }
            } else if constexpr (std::is_class_v<Value>) {
                using Meta = JsonMetaClass<Value>;
                writeSchemaType(writer, "object", nullable);
                writer.beginObject("properties");
                size_t index = 0;
                template for (constexpr auto field: Meta::fields) {
                    using Field = [:std::meta::type_of(field.reflection):];
                    writer.beginObject(Meta::properties[index++].name);
                    constexpr auto fieldConstraints = jsonConstraintsOf<Field>(field.reflection);
                    static_assert(fieldConstraints.error.empty(), fieldConstraints.error);
                    writeSchemaBody<Field>(writer, false, &fieldConstraints, 0);
                    writer.endObject();
                }
                writer.endObject();
                writer.beginArray("required");
                index = 0;
                template for (constexpr auto field: Meta::fields) {
                    using FieldType = [:std::meta::type_of(field.reflection):];
                    using Field = std::remove_cvref_t<FieldType>;
                    if constexpr (!is_json_optional<Field>) {
                        writer.write(Meta::properties[index].name);
                    }
                    ++index;
                }
                writer.endArray();
            } else if constexpr (std::is_enum_v<Value>) {
                using Meta = JsonMetaEnum<Value>;
                if constexpr (Meta::enumerators.empty()) {
                    if (nullable) {
                        writeSchemaType(writer, "null", false);
                    } else {
                        writer.beginObject("not");
                        writer.endObject();
                    }
                } else {
                    writeSchemaType(writer, "string", nullable);
                    writer.beginArray("enum");
                    std::vector<std::string_view> names;
                    template for (constexpr auto entity: Meta::enumerators) {
                        const auto name = Meta::toString([:entity:]);
                        if (std::find(names.begin(), names.end(), *name) == names.end()) {
                            names.push_back(*name);
                            writer.write(*name);
                        }
                    }
                    if (nullable) {
                        writer.write(nullptr);
                    }
                    writer.endArray();
                }
            } else {
                static_assert(false, "JsonSchema: unsupported type");
            }
        }

        template<typename Variant, std::size_t Index>
        void writeVariantAlternatives(JsonWriter &writer) {
            if constexpr (Index < std::variant_size_v<Variant>) {
                using Alternative = std::variant_alternative_t<Index, Variant>;
                writer.beginObject();
                writer.write("type", std::string_view("object"));
                writer.beginObject("properties");
                writer.beginObject("index");
                writer.write("const", Index);
                writer.endObject();
                writer.beginObject("value");
                writeSchemaBody<Alternative>(writer);
                writer.endObject();
                writer.endObject();
                writer.beginArray("required");
                writer.write(std::string_view("index"));
                writer.write(std::string_view("value"));
                writer.endArray();
                writer.endObject();
                writeVariantAlternatives<Variant, Index + 1>(writer);
            }
        }
    }

    template<typename T>
    void schema(std::ostream &output, const size_t indent = 2) {
        output.exceptions(std::ios::badbit | std::ios::failbit);
        JsonWriter writer(output, indent);
        writer.beginObject();
        detail::writeSchemaBody<T>(writer);
        writer.endObject();
    }

    template<typename T>
    std::string schema(const size_t indent = 2) {
        std::ostringstream output;
        output.exceptions(std::ios::badbit | std::ios::failbit);
        schema<T>(output, indent);
        return output.str();
    }
}
