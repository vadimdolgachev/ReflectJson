#include <rj/JsonWriter.h>

#include <map>

int main() {
    rj::toJson(std::map<double, int>{});
}
