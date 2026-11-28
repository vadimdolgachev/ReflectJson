#include <rj/JsonSchema.h>

#include <string>
#include <vector>

#if defined(ReflectJson_CASE_minimum_string)
struct Value { [[= rj::minimum{0}]] std::string field; };
#elif defined(ReflectJson_CASE_maximum_string)
struct Value { [[= rj::maximum{0}]] std::string field; };
#elif defined(ReflectJson_CASE_min_length_int)
struct Value { [[= rj::minLength{1}]] int field; };
#elif defined(ReflectJson_CASE_max_length_int)
struct Value { [[= rj::maxLength{1}]] int field; };
#elif defined(ReflectJson_CASE_min_items_int)
struct Value { [[= rj::minItems{1}]] int field; };
#elif defined(ReflectJson_CASE_max_items_int)
struct Value { [[= rj::maxItems{1}]] int field; };
#elif defined(ReflectJson_CASE_minimum_maximum_order)
struct Value { [[= rj::minimum{2}, = rj::maximum{1}]] int field; };
#elif defined(ReflectJson_CASE_min_length_max_length_order)
struct Value { [[= rj::minLength{3}, = rj::maxLength{2}]] std::string field; };
#elif defined(ReflectJson_CASE_min_items_max_items_order)
struct Value { [[= rj::minItems{3}, = rj::maxItems{2}]] std::vector<int> field; };
#elif defined(ReflectJson_CASE_ignore_minimum)
struct Value { [[= rj::ignore{}, = rj::minimum{0}]] int field; };
#elif defined(ReflectJson_CASE_duplicate_minimum)
struct Value { [[= rj::minimum{0}, = rj::minimum{1}]] int field; };
#elif defined(ReflectJson_CASE_negative_min_length)
struct Value { [[= rj::minLength{-1}]] std::string field; };
#elif defined(ReflectJson_CASE_negative_min_items)
struct Value { [[= rj::minItems{-1}]] std::vector<int> field; };
#elif defined(ReflectJson_CASE_bool_minimum)
struct Value { [[= rj::minimum{0}]] bool field; };
#elif defined(ReflectJson_CASE_enum_maximum)
enum class Kind { A };
struct Value { [[= rj::maximum{1}]] Kind field; };
#elif defined(ReflectJson_CASE_min_items_string)
struct Value { [[= rj::minItems{1}]] std::string field; };
#elif defined(ReflectJson_CASE_min_length_vector)
struct Value { [[= rj::minLength{1}]] std::vector<int> field; };
#elif defined(ReflectJson_CASE_minimum_string_element)
struct Value { [[= rj::minimum{0}]] std::vector<std::string> field; };
#elif defined(ReflectJson_CASE_max_length_int_element)
struct Value { [[= rj::maxLength{1}]] std::vector<int> field; };
#elif defined(ReflectJson_CASE_minimum_bool_element)
struct Value { [[= rj::minimum{0}]] std::vector<bool> field; };
#elif defined(ReflectJson_CASE_min_length_nested_int)
struct Value { [[= rj::minLength{1}]] std::vector<std::vector<int>> field; };
#elif defined(ReflectJson_CASE_minimum_class_element)
struct Item { int value; };
struct Value { [[= rj::minimum{0}]] std::vector<Item> field; };
#elif defined(ReflectJson_CASE_pattern_int)
struct Value { [[= rj::pattern{"a"}]] int field; };
#elif defined(ReflectJson_CASE_pattern_vector_int)
struct Value { [[= rj::pattern{"a"}]] std::vector<int> field; };
#elif defined(ReflectJson_CASE_pattern_duplicate)
struct Value { [[= rj::pattern{"a"}, = rj::pattern{"b"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_ignore)
struct Value { [[= rj::ignore{}, = rj::pattern{"a"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_unclosed_class)
struct Value { [[= rj::pattern{"[a"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_unclosed_group)
struct Value { [[= rj::pattern{"(abc"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_quantifier)
struct Value { [[= rj::pattern{"*a"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_brace)
struct Value { [[= rj::pattern{"a{2,1}"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_escape)
struct Value { [[= rj::pattern{"\\q"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_hex)
struct Value { [[= rj::pattern{"\\x1"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_range)
struct Value { [[= rj::pattern{"[z-a]"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_named_group)
struct Value { [[= rj::pattern{"(?<name>a)"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_unicode_prop)
struct Value { [[= rj::pattern{"\\p{L}"}]] std::string field; };
#elif defined(ReflectJson_CASE_pattern_bad_backref)
struct Value { [[= rj::pattern{"\\2(a)"}]] std::string field; };
#else
#error Select a validation rejection case
#endif

int main() {
    (void) rj::schema<Value>(0);
}
