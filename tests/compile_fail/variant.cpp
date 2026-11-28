#include <rj/JsonWriter.h>

#include <variant>

int main() {
    rj::toJson(std::variant<int *, int>{});
}
