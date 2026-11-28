#include <rj/Annotations.h>
#include <rj/JsonReader.h>
#include <rj/JsonWriter.h>

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {
    struct Human {
        [[= rj::rename{"first_name"}, = rj::minLength{1}, = rj::maxLength{64}]]
        std::string name;
    };

    struct Employee final : Human {
        [[= rj::minimum{0}, = rj::maximum{1000000}]]
        int id;

        [[= rj::minimum{0.0}, = rj::maximum{1000000.0}]]
        double salary;

        [[= rj::minItems{1}, = rj::maxItems{5},
            = rj::minLength{1}, = rj::maxLength{32},
            = rj::pattern{"^[A-Za-z0-9+#]+$"}]]
        std::vector<std::string> skills;

        [[= rj::ignore{}]]
        std::string password;

        enum class State {
            Hired [[= rj::rename("hired")]],
            Fired [[= rj::rename("fired")]]
        };

        State state;
    };
}

int main() {
    std::stringstream stream(
        R"({"state": "hired", "id": 42, "first_name": "Alice", "salary": 5000.5, "skills": ["C++", "JSON"]})");
    auto employee = rj::fromJson<Employee>(stream);
    std::stringstream stream2(R"({"id": 43})");
    rj::mergePatch(stream2, employee);
    rj::toJson(employee, std::cout);
    std::cout << '\n';

    std::stringstream invalid(R"({"state":"hired","id":-1,"first_name":"Alice","salary":5000.5,"skills":["C++"]})");
    try {
        rj::fromJson<Employee>(invalid);
    } catch (const rj::JsonError &error) {
        std::cout << "rejected: " << error.what() << '\n';
    }

    std::stringstream
            invalidSkill(R"({"state":"hired","id":42,"first_name":"Alice","salary":5000.5,"skills":["C--"]})");
    try {
        rj::fromJson<Employee>(invalidSkill);
    } catch (const rj::JsonError &error) {
        std::cout << "rejected: " << error.what() << '\n';
    }
    return 0;
}
