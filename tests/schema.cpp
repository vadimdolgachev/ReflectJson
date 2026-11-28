#include <rj/JsonSchema.h>

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
    size_t checks = 0;

    void require(const bool condition, const char *message) {
        ++checks;
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    struct Person {
        int id;
        std::string name;
        double salary;
        std::vector<int> values;
    };

    struct Nested {
        std::optional<int> count;
        std::array<std::string, 2> names;
        int values[2];
    };

    struct Base {
        [[= rj::rename{"renamed"}]]
        int value;
    };

    struct Derived final : Base {
        [[= rj::ignore{}]]
        std::string ignored;
        std::optional<bool> active;
    };

    struct Escaped {
        [[= rj::rename{"a\"b\n"}]]
        int value;
    };

    enum class Status { Hired, Fired, Alias = Hired };
    enum Plain { Off, On };
    enum class EmptyEnum {};

    struct ValidatedNumber {
        [[= rj::minimum{-2}, = rj::maximum{2}]]
        int value;
    };

    struct ValidatedText {
        [[= rj::minLength{2}, = rj::maxLength{3}]]
        std::string value;
    };

    struct ValidatedView {
        [[= rj::minLength{1}]]
        std::string_view value;
    };

    struct ValidatedPattern {
        [[= rj::pattern{"^[a-z]+$"}]]
        std::string value;
    };

    struct ValidatedPatternElements {
        [[= rj::minItems{1}, = rj::pattern{"^[a-z]+$"}]]
        std::vector<std::string> values;
    };

    struct ValidatedPatternOptional {
        [[= rj::pattern{"^[a-z]+$"}]]
        std::optional<std::string> value;
    };

    struct ValidatedPatternWithLength {
        [[= rj::minLength{1}, = rj::pattern{"^[a-z]+$"}]]
        std::string value;
    };

    struct ValidatedItems {
        [[= rj::minItems{1}, = rj::maxItems{2}]]
        std::vector<int> value;
    };

    struct ValidatedElements {
        [[= rj::minimum{1}, = rj::maximum{3}]]
        std::vector<int> values;
    };

    struct ValidatedElementText {
        [[= rj::minLength{2}, = rj::maxLength{3}]]
        std::vector<std::string> values;
    };

    struct ValidatedNestedElements {
        [[= rj::minimum{0}]]
        std::vector<std::vector<int>> values;
    };

    struct ValidatedOptionalElements {
        [[= rj::minimum{0}]]
        std::vector<std::optional<int>> values;
    };

    struct ValidatedContainerElements {
        [[= rj::minItems{1}, = rj::minimum{0}]]
        std::vector<int> values;
    };

    struct ValidatedNestedContainerElements {
        [[= rj::minItems{1}, = rj::minimum{0}]]
        std::vector<std::vector<int>> values;
    };

    struct ValidatedOptional {
        [[= rj::minimum{0}]]
        std::optional<int> value;
    };

    struct ValidatedWideBounds {
        [[= rj::minimum{9007199254740993LL}]]
        std::int64_t large;

        [[= rj::maximum{18446744073709551615ULL}]]
        std::uint64_t wide;

        [[= rj::minimum{-1.5}, = rj::maximum{1.5}]]
        double ratio;
    };

    struct ValidatedRenamed {
        [[= rj::rename{"renamed"}, = rj::minimum{0}]]
        int value;
    };

    struct ValidatedBase {
        [[= rj::minimum{1}]]
        int base;
    };

    struct ValidatedDerived : ValidatedBase {
        [[= rj::maxLength{2}]]
        std::string name;
    };

    struct EnumBase {
        [[= rj::rename{"state"}]]
        Status status;
    };

    struct EnumObject : EnumBase {
        std::optional<Status> maybe;
        std::vector<Status> values;
        [[= rj::ignore{}]]
        Status ignored;
    };

    struct EmptyEnumObject {
        EmptyEnum required;
        std::optional<EmptyEnum> maybe;
    };

    void checkPerson() {
        const std::string expected = R"({
  "type": "object",
  "properties": {
    "id": {"type": "integer"},
    "name": {"type": "string"},
    "salary": {"type": "number"},
    "values": {
      "type": "array",
      "items": {"type": "integer"}
    }
  },
  "required": ["id", "name", "salary", "values"]
})";
        require(rj::schema<Person>() == expected, "Pretty Person schema");
        require(rj::schema<Person>(0) == R"({"type":"object","properties":{"id":{"type":"integer"},"name":{"type":"string"},"salary":{"type":"number"},"values":{"type":"array","items":{"type":"integer"}}},"required":["id","name","salary","values"]})",
                "Compact Person schema");
    }

    void checkScalarsAndContainers() {
        require(rj::schema<bool>(0) == R"({"type":"boolean"})", "Boolean schema");
        require(rj::schema<int>(0) == R"({"type":"integer"})", "Integer schema");
        require(rj::schema<double>(0) == R"({"type":"number"})", "Number schema");
        require(rj::schema<std::string>(0) == R"({"type":"string"})", "String schema");
        require(rj::schema<std::string_view>(0) == R"({"type":"string"})", "String view schema");
        require(rj::schema<std::nullptr_t>(0) == R"({"type":"null"})", "Null schema");
        require(rj::schema<std::optional<int>>(0) == R"({"type":["integer","null"]})", "Optional schema");
        require(rj::schema<std::optional<std::optional<int>>>(0) == R"({"type":["integer","null"]})",
                "Nested optional schema");
        require(rj::schema<std::optional<std::nullptr_t>>(0) == R"({"type":"null"})",
                "Optional null schema");
        require(rj::schema<std::optional<std::vector<int>>>(0)
                == R"({"type":["array","null"],"items":{"type":"integer"}})", "Optional array schema");
        require(rj::schema<std::vector<std::optional<std::string>>>(0)
                == R"({"type":"array","items":{"type":["string","null"]}})", "Array items schema");
        require(rj::schema<Nested>(0)
                == R"({"type":"object","properties":{"count":{"type":["integer","null"]},"names":{"type":"array","items":{"type":"string"}},"values":{"type":"array","items":{"type":"integer"}}},"required":["names","values"]})",
                "Nested object schema");
    }

    void checkMetadata() {
        require(rj::schema<Derived>(0)
                == R"({"type":"object","properties":{"renamed":{"type":"integer"},"active":{"type":["boolean","null"]}},"required":["renamed"]})",
                "Inheritance and annotations schema");
        require(rj::schema<Escaped>(0)
                == R"({"type":"object","properties":{"a\"b\n":{"type":"integer"}},"required":["a\"b\n"]})",
                "Escaped property name");
    }

    void checkEnums() {
        require(rj::schema<Status>(0) == R"({"type":"string","enum":["Hired","Fired"]})",
                "Enum aliases use the first declared JSON name");
        require(rj::schema<Status>() == R"({"type": "string", "enum": ["Hired", "Fired"]})",
                "Pretty enum schema");
        require(rj::schema<Plain>(0) == R"({"type":"string","enum":["Off","On"]})",
                "Unscoped enum schema");
        require(rj::schema<std::optional<Status>>(0)
                == R"({"type":["string","null"],"enum":["Hired","Fired",null]})",
                "Optional enum accepts both named strings and null");
        require(rj::schema<std::optional<std::optional<Status>>>(0)
                == rj::schema<std::optional<Status>>(0), "Nested optional enum schema");
        require(rj::schema<std::vector<Status>>(0)
                == R"({"type":"array","items":{"type":"string","enum":["Hired","Fired"]}})",
                "Enum array items");
        require(rj::schema<EnumObject>(0)
                == R"({"type":"object","properties":{"state":{"type":"string","enum":["Hired","Fired"]},"maybe":{"type":["string","null"],"enum":["Hired","Fired",null]},"values":{"type":"array","items":{"type":"string","enum":["Hired","Fired"]}}},"required":["state","values"]})",
                "Inherited and annotated enum schemas share JSON names");
        require(rj::schema<EmptyEnum>(0) == R"({"not":{}})", "Empty enum has no valid JSON values");
        require(rj::schema<EmptyEnum>() == "{\n  \"not\": {}\n}", "Pretty empty enum schema");
        require(rj::schema<std::optional<EmptyEnum>>(0) == R"({"type":"null"})",
                "Optional empty enum accepts only null");
        require(rj::schema<std::vector<EmptyEnum>>(0) == R"({"type":"array","items":{"not":{}}})",
                "Empty enum array schema");
        require(rj::schema<EmptyEnumObject>(0)
                == R"({"type":"object","properties":{"required":{"not":{}},"maybe":{"type":"null"}},"required":["required"]})",
                "Empty enum object schema");
    }

    void checkValidators() {
        require(rj::schema<ValidatedNumber>(0)
                == R"({"type":"object","properties":{"value":{"type":"integer","minimum":-2,"maximum":2}},"required":["value"]})",
                "Numeric validation schema");
        require(rj::schema<ValidatedText>(0)
                == R"({"type":"object","properties":{"value":{"type":"string","minLength":2,"maxLength":3}},"required":["value"]})",
                "String validation schema");
        require(rj::schema<ValidatedText>()
                == "{\n  \"type\": \"object\",\n  \"properties\": {\n    \"value\": {\"type\": \"string\", \"minLength\": 2, \"maxLength\": 3}\n  },\n  \"required\": [\"value\"]\n}",
                "Pretty validation schema");
        require(rj::schema<ValidatedView>(0)
                == R"({"type":"object","properties":{"value":{"type":"string","minLength":1}},"required":["value"]})",
                "String view validation schema");
        require(rj::schema<ValidatedPattern>(0)
                == R"({"type":"object","properties":{"value":{"type":"string","pattern":"^[a-z]+$"}},"required":["value"]})",
                "Pattern validation schema");
        require(rj::schema<ValidatedPatternElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"string","pattern":"^[a-z]+$"},"minItems":1}},"required":["values"]})",
                "Pattern element validation schema");
        require(rj::schema<ValidatedPatternOptional>(0)
                == R"({"type":"object","properties":{"value":{"type":["string","null"],"pattern":"^[a-z]+$"}},"required":[]})",
                "Optional pattern validation schema");
        require(rj::schema<ValidatedPatternWithLength>(0)
                == R"({"type":"object","properties":{"value":{"type":"string","minLength":1,"pattern":"^[a-z]+$"}},"required":["value"]})",
                "Pattern combines with string length");
        require(rj::schema<ValidatedItems>(0)
                == R"({"type":"object","properties":{"value":{"type":"array","items":{"type":"integer"},"minItems":1,"maxItems":2}},"required":["value"]})",
                "Collection validation schema");
        require(rj::schema<ValidatedElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"integer","minimum":1,"maximum":3}}},"required":["values"]})",
                "Numeric element validation schema");
        require(rj::schema<ValidatedElementText>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"string","minLength":2,"maxLength":3}}},"required":["values"]})",
                "String element validation schema");
        require(rj::schema<ValidatedNestedElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"array","items":{"type":"integer","minimum":0}}}},"required":["values"]})",
                "Nested element validation schema");
        require(rj::schema<ValidatedOptionalElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":["integer","null"],"minimum":0}}},"required":["values"]})",
                "Optional element validation schema");
        require(rj::schema<ValidatedContainerElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"integer","minimum":0},"minItems":1}},"required":["values"]})",
                "Container and element validation schema");
        require(rj::schema<ValidatedNestedContainerElements>(0)
                == R"({"type":"object","properties":{"values":{"type":"array","items":{"type":"array","items":{"type":"integer","minimum":0}},"minItems":1}},"required":["values"]})",
                "Nested container and element validation schema");
        require(rj::schema<ValidatedOptional>(0)
                == R"({"type":"object","properties":{"value":{"type":["integer","null"],"minimum":0}},"required":[]})",
                "Optional validation schema");
        require(rj::schema<ValidatedWideBounds>(0)
                == R"({"type":"object","properties":{"large":{"type":"integer","minimum":9007199254740993},"wide":{"type":"integer","maximum":18446744073709551615},"ratio":{"type":"number","minimum":-1.5,"maximum":1.5}},"required":["large","wide","ratio"]})",
                "Numeric bound categories are preserved");
        require(rj::schema<ValidatedRenamed>(0)
                == R"({"type":"object","properties":{"renamed":{"type":"integer","minimum":0}},"required":["renamed"]})",
                "Renamed fields keep validation schema");
        require(rj::schema<ValidatedDerived>(0)
                == R"({"type":"object","properties":{"base":{"type":"integer","minimum":1},"name":{"type":"string","maxLength":2}},"required":["base","name"]})",
                "Inherited fields keep validation schema");
    }
}

int main() {
    try {
        checkPerson();
        checkScalarsAndContainers();
        checkMetadata();
        checkEnums();
        checkValidators();
        std::cout << "Schema checks passed: " << checks << '\n';
    } catch (const std::exception &error) {
        std::cerr << "Schema failure after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
