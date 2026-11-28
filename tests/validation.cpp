#include <rj/JsonReader.h>
#include <rj/JsonWriter.h>

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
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
            require(std::string_view(error.what()) == message, "Unexpected validation diagnostic");
            return;
        }
        throw std::runtime_error("Expected validation rejection");
    }

    template<typename T>
    void rejectsRead(const std::string_view text, const std::string_view message) {
        rejectsJson([&] { static_cast<void>(read<T>(text)); }, message);
    }

    struct SignedBound {
        [[= rj::minimum{-2}, = rj::maximum{2}]]
        int value = 0;
    };

    struct UnsignedBound {
        [[= rj::minimum{0}, = rj::maximum{10}]]
        unsigned value = 0;
    };

    struct FloatingBound {
        [[= rj::minimum{-1.5}, = rj::maximum{1.5}]]
        double value = 0;
    };

    struct LargeBound {
        [[= rj::minimum{9007199254740993LL}]]
        std::int64_t value = 0;
    };

    struct WideBound {
        [[= rj::maximum{18446744073709551615ULL}]]
        std::uint64_t value = 0;
    };

    struct MixedIntegerBound {
        [[= rj::minimum{-0.5}, = rj::maximum{1.5}]]
        int value = 0;
    };

    struct MixedDoubleBound {
        [[= rj::minimum{0}, = rj::maximum{2}]]
        double value = 0;
    };

    struct StringBound {
        [[= rj::minLength{2}, = rj::maxLength{3}]]
        std::string value;
    };

    struct UnicodeBound {
        [[= rj::minLength{2}, = rj::maxLength{2}]]
        std::string value;
    };

    struct VectorBound {
        [[= rj::minItems{1}, = rj::maxItems{2}]]
        std::vector<int> value;
    };

    struct ArrayBound {
        [[= rj::minItems{2}, = rj::maxItems{2}]]
        std::array<int, 2> value{};
    };

    struct RawBound {
        [[= rj::minItems{2}, = rj::maxItems{2}]]
        int value[2]{};
    };

    struct FixedTooSmall {
        [[= rj::minItems{3}]]
        std::array<int, 2> value{};
    };

    struct OptionalNumber {
        [[= rj::minimum{0}, = rj::maximum{10}]]
        std::optional<int> value;
    };

    struct OptionalText {
        [[= rj::minLength{2}, = rj::maxLength{2}]]
        std::optional<std::string> value;
    };

    struct NumericElements {
        [[= rj::minimum{1}, = rj::maximum{3}]]
        std::vector<int> values;
    };

    struct StringElements {
        [[= rj::minLength{2}, = rj::maxLength{3}]]
        std::vector<std::string> values;
    };

    struct NestedNumericElements {
        [[= rj::minimum{0}]]
        std::vector<std::vector<int>> values;
    };

    struct OptionalNumericElements {
        [[= rj::minimum{0}]]
        std::vector<std::optional<int>> values;
    };

    struct ArrayStringElements {
        [[= rj::maxLength{2}]]
        std::array<std::string, 2> values{};
    };

    struct RawNumericElements {
        [[= rj::minimum{0}]]
        int values[2]{};
    };

    struct ContainerAndElements {
        [[= rj::minItems{1}, = rj::minimum{0}]]
        std::vector<int> values;
    };

    struct NestedContainerAndElements {
        [[= rj::minItems{1}, = rj::minimum{0}]]
        std::vector<std::vector<int>> values;
    };

    struct PatternText {
        [[= rj::pattern{"^[a-z][a-z0-9_]{2,15}$"}]]
        std::string value;
    };

    struct PatternSearch {
        [[= rj::pattern{"b"}]]
        std::string value;
    };

    struct PatternOptional {
        [[= rj::pattern{"^(foo|bar)$"}]]
        std::optional<std::string> value;
    };

    struct PatternElements {
        [[= rj::pattern{"^(foo|bar)$"}]]
        std::vector<std::string> values;
    };

    struct PatternAdvanced {
        [[= rj::pattern{R"(^(a)\1$)"}]]
        std::string doubled;

        [[= rj::pattern{R"(^(?=.*\d)[A-Za-z0-9]+$)"}]]
        std::string mixed;

        [[= rj::pattern{R"(^\d{3}-\d{2}$)"}]]
        std::string code;

        [[= rj::pattern{R"(^\x41\u0042$)"}]]
        std::string escaped;
    };

    struct PatternUnicode {
        [[= rj::pattern{"^.{2}$"}]]
        std::string value;
    };

    struct PatternPatchTarget {
        [[= rj::pattern{"^[a-z]+$"}]]
        std::string name = "old";
    };

    struct RenamedBound {
        [[= rj::rename{"renamed"}, = rj::minimum{0}]]
        int value = 0;
    };

    struct BoundedBase {
        [[= rj::minimum{1}]]
        int base = 1;
    };

    struct BoundedDerived : BoundedBase {
        [[= rj::maxLength{2}]]
        std::string name;
    };

    struct ChildBound {
        [[= rj::minimum{1}, = rj::maximum{2}]]
        int value = 1;
    };

    struct ParentBound {
        [[= rj::minItems{1}]]
        std::vector<ChildBound> children;
    };

    struct PatchTarget {
        [[= rj::minimum{0}]]
        int id = 7;

        [[= rj::minLength{1}, = rj::maxLength{3}]]
        std::string name = "old";

        [[= rj::minimum{0}]]
        std::optional<int> maybe = 1;
    };

    struct NestedPatchChild {
        [[= rj::minimum{1}]]
        int value = 1;
    };

    struct NestedPatchTarget {
        NestedPatchChild child;

        [[= rj::minLength{1}]]
        std::string name = "x";
    };

    struct Tracked {
        inline static int constructions = 0;

        [[= rj::minimum{0}]]
        int value = 0;

        Tracked() {
            ++constructions;
        }
    };

    struct WriterBound {
        [[= rj::minimum{0}, = rj::maximum{1}]]
        int value = 0;
    };

    void checkNumbers() {
        require(read<SignedBound>(R"({"value":-2})").value == -2, "Signed minimum is inclusive");
        require(read<SignedBound>(R"({"value":2})").value == 2, "Signed maximum is inclusive");
        rejectsRead<SignedBound>(R"({"value":-3})", "Field 'value' is below minimum");
        rejectsRead<SignedBound>(R"({"value":3})", "Field 'value' is above maximum");

        require(read<UnsignedBound>(R"({"value":0})").value == 0, "Unsigned minimum is inclusive");
        require(read<UnsignedBound>(R"({"value":10})").value == 10, "Unsigned maximum is inclusive");
        rejectsRead<UnsignedBound>(R"({"value":11})", "Field 'value' is above maximum");

        require(read<FloatingBound>(R"({"value":-1.5})").value == -1.5, "Floating minimum is inclusive");
        require(read<FloatingBound>(R"({"value":1.5})").value == 1.5, "Floating maximum is inclusive");
        rejectsRead<FloatingBound>(R"({"value":-1.6})", "Field 'value' is below minimum");
        rejectsRead<FloatingBound>(R"({"value":1.6})", "Field 'value' is above maximum");

        require(read<LargeBound>(R"({"value":9007199254740993})").value == 9007199254740993LL,
                "64-bit integer bound is exact");
        rejectsRead<LargeBound>(R"({"value":9007199254740992})", "Field 'value' is below minimum");

        require(read<WideBound>(R"({"value":18446744073709551615})").value
                == std::numeric_limits<std::uint64_t>::max(), "Unsigned 64-bit bound is valid");

        require(read<MixedIntegerBound>(R"({"value":0})").value == 0, "Integer with floating bounds");
        rejectsRead<MixedIntegerBound>(R"({"value":-1})", "Field 'value' is below minimum");
        rejectsRead<MixedIntegerBound>(R"({"value":2})", "Field 'value' is above maximum");

        require(read<MixedDoubleBound>(R"({"value":0.0})").value == 0.0, "Double with integer bounds");
        rejectsRead<MixedDoubleBound>(R"({"value":-0.5})", "Field 'value' is below minimum");
        rejectsRead<MixedDoubleBound>(R"({"value":2.5})", "Field 'value' is above maximum");
    }

    void checkStrings() {
        require(read<StringBound>(R"({"value":"ab"})").value == "ab", "Minimum string length is inclusive");
        require(read<StringBound>(R"({"value":"abc"})").value == "abc", "Maximum string length is inclusive");
        rejectsRead<StringBound>(R"({"value":"a"})", "Field 'value' is shorter than minLength");
        rejectsRead<StringBound>(R"({"value":"abcd"})", "Field 'value' is longer than maxLength");

        require(read<UnicodeBound>(R"({"value":"\ud83d\ude00a"})").value == "\xF0\x9F\x98\x80" "a",
                "String length counts Unicode code points");
        rejectsRead<UnicodeBound>(R"({"value":"\ud83d\ude00"})",
                                  "Field 'value' is shorter than minLength");
        rejectsRead<UnicodeBound>(R"({"value":"\ud83d\ude00ab"})",
                                  "Field 'value' is longer than maxLength");
    }

    void checkCollections() {
        require(read<VectorBound>(R"({"value":[1]})").value == std::vector<int>{1},
                "Minimum item count is inclusive");
        require(read<VectorBound>(R"({"value":[1,2]})").value == std::vector<int>{1, 2},
                "Maximum item count is inclusive");
        rejectsRead<VectorBound>(R"({"value":[]})", "Field 'value' has fewer items than minItems");
        rejectsRead<VectorBound>(R"({"value":[1,2,3]})", "Field 'value' has more items than maxItems");

        require(read<ArrayBound>(R"({"value":[1,2]})").value == std::array<int, 2>{1, 2},
                "std::array constraints");
        require(read<RawBound>(R"({"value":[1,2]})").value[1] == 2, "C array constraints");
        rejectsRead<FixedTooSmall>(R"({"value":[1,2]})",
                                   "Field 'value' has fewer items than minItems");
    }

    void checkElementConstraints() {
        require(read<NumericElements>(R"({"values":[1,2,3]})").values == std::vector<int>{1, 2, 3},
                "Numeric element constraints are inclusive");
        require(read<NumericElements>(R"({"values":[]})").values.empty(),
                "Empty container has no elements to constrain");
        rejectsRead<NumericElements>(R"({"values":[0]})",
                                     "Element of field 'values' is below minimum");
        rejectsRead<NumericElements>(R"({"values":[4]})",
                                     "Element of field 'values' is above maximum");

        require(read<StringElements>(R"({"values":["ab","abc"]})").values
                == std::vector<std::string>{"ab", "abc"}, "String element constraints");
        rejectsRead<StringElements>(R"({"values":["a"]})",
                                    "Element of field 'values' is shorter than minLength");
        rejectsRead<StringElements>(R"({"values":["abcd"]})",
                                    "Element of field 'values' is longer than maxLength");

        require(read<NestedNumericElements>(R"({"values":[[0,1],[2]]})").values.size() == 2,
                "Nested numeric element constraints");
        rejectsRead<NestedNumericElements>(R"({"values":[[0,-1]]})",
                                           "Element of field 'values' is below minimum");

        require(read<OptionalNumericElements>(R"({"values":[0,null,2]})").values.size() == 3,
                "Null optional elements are accepted");
        rejectsRead<OptionalNumericElements>(R"({"values":[null,-1]})",
                                             "Element of field 'values' is below minimum");

        const auto strings = read<ArrayStringElements>(R"({"values":["ab","cd"]})");
        require(strings.values[0] == "ab" && strings.values[1] == "cd",
                "std::array element constraints");
        rejectsRead<ArrayStringElements>(R"({"values":["abc","cd"]})",
                                         "Element of field 'values' is longer than maxLength");

        const auto raw = read<RawNumericElements>(R"({"values":[0,1]})");
        require(raw.values[0] == 0 && raw.values[1] == 1, "C array element constraints");
        rejectsRead<RawNumericElements>(R"({"values":[-1,0]})",
                                        "Element of field 'values' is below minimum");

        require(read<ContainerAndElements>(R"({"values":[0,1]})").values.size() == 2,
                "Container and element constraints combine");
        rejectsRead<ContainerAndElements>(R"({"values":[]})",
                                          "Field 'values' has fewer items than minItems");
        rejectsRead<ContainerAndElements>(R"({"values":[-1]})",
                                          "Element of field 'values' is below minimum");

        require(read<NestedContainerAndElements>(R"({"values":[[0,1],[]]})").values.size() == 2,
                "Container size applies to the outer array");
        rejectsRead<NestedContainerAndElements>(R"({"values":[]})",
                                                "Field 'values' has fewer items than minItems");
        rejectsRead<NestedContainerAndElements>(R"({"values":[[0,-1]]})",
                                                "Element of field 'values' is below minimum");
    }

    void checkPatterns() {
        require(read<PatternText>(R"({"value":"alice_1"})").value == "alice_1",
                "Pattern matches a valid string");
        rejectsRead<PatternText>(R"({"value":"Alice"})",
                                 "Field 'value' does not match pattern");
        rejectsRead<PatternText>(R"({"value":"ab"})",
                                 "Field 'value' does not match pattern");

        require(read<PatternSearch>(R"({"value":"abc"})").value == "abc",
                "Pattern searches for a substring");
        rejectsRead<PatternSearch>(R"({"value":"ac"})",
                                   "Field 'value' does not match pattern");

        require(!read<PatternOptional>(R"({"value":null})").value,
                "Null optional skips pattern validation");
        require(read<PatternOptional>(R"({"value":"foo"})").value == "foo",
                "Optional pattern match");
        rejectsRead<PatternOptional>(R"({"value":"baz"})",
                                     "Field 'value' does not match pattern");

        require(read<PatternElements>(R"({"values":["foo","bar"]})").values
                == std::vector<std::string>{"foo", "bar"}, "Element pattern match");
        rejectsRead<PatternElements>(R"({"values":["foo","baz"]})",
                                     "Element of field 'values' does not match pattern");

        const auto advanced = read<PatternAdvanced>(
            R"({"doubled":"aa","mixed":"a1","code":"123-45","escaped":"AB"})");
        require(advanced.doubled == "aa" && advanced.mixed == "a1"
                && advanced.code == "123-45" && advanced.escaped == "AB",
                "Groups, lookahead, quantifiers and escapes");
        rejectsRead<PatternAdvanced>(
            R"({"doubled":"ab","mixed":"a1","code":"123-45","escaped":"AB"})",
            "Field 'doubled' does not match pattern");
        rejectsRead<PatternAdvanced>(
            R"({"doubled":"aa","mixed":"abc","code":"123-45","escaped":"AB"})",
            "Field 'mixed' does not match pattern");
        rejectsRead<PatternAdvanced>(
            R"({"doubled":"aa","mixed":"a1","code":"12-345","escaped":"AB"})",
            "Field 'code' does not match pattern");
        rejectsRead<PatternAdvanced>(
            R"({"doubled":"aa","mixed":"a1","code":"123-45","escaped":"A"})",
            "Field 'escaped' does not match pattern");

        require(read<PatternUnicode>(R"({"value":"éa"})").value == "éa",
                "Pattern uses Unicode code points");
        rejectsRead<PatternUnicode>(R"({"value":"é"})",
                                    "Field 'value' does not match pattern");

        PatternPatchTarget target;
        std::istringstream update(R"({"name":"new"})");
        rj::fromJson(update, target);
        require(target.name == "new", "Pattern update");
        std::istringstream invalidUpdate(R"({"name":"New"})");
        rejectsJson([&] { rj::fromJson(invalidUpdate, target); },
                    "Field 'name' does not match pattern");
        require(target.name == "new", "Failed pattern update preserves target");

        std::istringstream patch(R"({"name":"next"})");
        rj::mergePatch(patch, target);
        require(target.name == "next", "Pattern merge patch");
        std::istringstream invalidPatch(R"({"name":"Next"})");
        rejectsJson([&] { rj::mergePatch(invalidPatch, target); },
                    "Field 'name' does not match pattern");
        require(target.name == "next", "Failed pattern patch preserves target");
    }

    void checkOptionals() {
        require(!read<OptionalNumber>("{}").value, "Absent optional is accepted");
        require(!read<OptionalNumber>(R"({"value":null})").value, "Null optional is accepted");
        require(read<OptionalNumber>(R"({"value":0})").value == 0, "Optional minimum is inclusive");
        require(read<OptionalNumber>(R"({"value":10})").value == 10, "Optional maximum is inclusive");
        rejectsRead<OptionalNumber>(R"({"value":-1})", "Field 'value' is below minimum");
        rejectsRead<OptionalNumber>(R"({"value":11})", "Field 'value' is above maximum");

        require(!read<OptionalText>(R"({"value":null})").value, "Null optional string is accepted");
        require(read<OptionalText>(R"({"value":"ab"})").value == "ab", "Optional string constraints");
        rejectsRead<OptionalText>(R"({"value":"a"})", "Field 'value' is shorter than minLength");
        rejectsRead<OptionalText>(R"({"value":"abc"})", "Field 'value' is longer than maxLength");
    }

    void checkNestingAndInheritance() {
        require(read<RenamedBound>(R"({"renamed":1})").value == 1, "Renamed field with validator");
        rejectsRead<RenamedBound>(R"({"renamed":-1})", "Field 'renamed' is below minimum");

        const auto derived = read<BoundedDerived>(R"({"base":1,"name":"ok"})");
        require(derived.base == 1 && derived.name == "ok", "Inherited constrained field");
        rejectsRead<BoundedDerived>(R"({"base":0,"name":"ok"})", "Field 'base' is below minimum");
        rejectsRead<BoundedDerived>(R"({"base":1,"name":"long"})", "Field 'name' is longer than maxLength");

        const auto parent = read<ParentBound>(R"({"children":[{"value":2}]})");
        require(parent.children.size() == 1 && parent.children[0].value == 2, "Nested constrained object");
        rejectsRead<ParentBound>(R"({"children":[]})", "Field 'children' has fewer items than minItems");
        rejectsRead<ParentBound>(R"({"children":[{"value":3}]})", "Field 'value' is above maximum");
    }

    void checkUpdates() {
        PatchTarget target;
        std::istringstream complete(R"({"id":2,"name":"new","maybe":null})");
        rj::fromJson(complete, target);
        require(target.id == 2 && target.name == "new" && !target.maybe, "Constrained update");

        std::istringstream invalid(R"({"id":-1,"name":"new"})");
        rejectsJson([&] { rj::fromJson(invalid, target); }, "Field 'id' is below minimum");
        require(target.id == 2 && target.name == "new" && !target.maybe,
                "Failed constrained update preserves target");

        std::istringstream patch(R"({"name":"x"})");
        rj::mergePatch(patch, target);
        require(target.id == 2 && target.name == "x" && !target.maybe, "Patch preserves absent fields");

        std::istringstream invalidPatch(R"({"name":""})");
        rejectsJson([&] { rj::mergePatch(invalidPatch, target); },
                    "Field 'name' is shorter than minLength");
        require(target.id == 2 && target.name == "x" && !target.maybe,
                "Failed constrained patch preserves target");

        std::istringstream maybePatch(R"({"maybe":2})");
        rj::mergePatch(maybePatch, target);
        require(target.maybe == 2, "Patch validates engaged optional");

        std::istringstream invalidMaybe(R"({"maybe":-1})");
        rejectsJson([&] { rj::mergePatch(invalidMaybe, target); },
                    "Field 'maybe' is below minimum");
        require(target.maybe == 2, "Failed optional patch preserves target");

        NestedPatchTarget nested;
        std::istringstream nestedPatch(R"({"child":{"value":0}})");
        rejectsJson([&] { rj::mergePatch(nestedPatch, nested); },
                    "Field 'value' is below minimum");
        require(nested.child.value == 1 && nested.name == "x",
                "Failed nested patch preserves target");
    }

    void checkValidationPrecedesConstruction() {
        Tracked::constructions = 0;
        rejectsRead<Tracked>(R"({"value":-1})", "Field 'value' is below minimum");
        require(Tracked::constructions == 0, "Constraint validation precedes construction");
    }

    void checkWriterDoesNotValidate() {
        require(rj::toJson(WriterBound{2}, 0) == R"({"value":2})",
                "Writer does not enforce reader constraints");
    }
}

int main() {
    try {
        checkNumbers();
        checkStrings();
        checkCollections();
        checkElementConstraints();
        checkPatterns();
        checkOptionals();
        checkNestingAndInheritance();
        checkUpdates();
        checkValidationPrecedesConstruction();
        checkWriterDoesNotValidate();
        std::cout << "Validation checks passed: " << checks << '\n';
    } catch (const std::exception &error) {
        std::cerr << "Validation failure after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
