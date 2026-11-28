#include <rj/Annotations.h>
#include <rj/JsonAdapter.h>
#include <rj/JsonReader.h>
#include <rj/JsonWriter.h>
#include <rj/JsonSchema.h>

#include <iostream>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

namespace {
    struct UserId final {
        int value = 0;
    };
}

template<>
struct rj::JsonAdapter<UserId> {
    static constexpr bool enabled = true;
    using Value = int;

    static Value toJson(const UserId &id) {
        return id.value;
    }

    static UserId fromJson(const Value &value) {
        return {value};
    }
};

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

    struct Account {
        [[= rj::minimum{0}]]
        UserId id;

        std::unordered_map<std::string, std::string> labels;

        std::variant<int, std::string> contact;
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

    std::stringstream accountStream(
        R"({"id":7,"labels":{"role":"admin","team":"core"},"contact":{"index":1,"value":"alice@example.com"}})");
    auto account = rj::fromJson<Account>(accountStream);
    rj::toJson(account, std::cout);
    std::cout << '\n';

    std::cout << "Schema for account:\n";
    rj::schema<Account>(std::cout, 2);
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
