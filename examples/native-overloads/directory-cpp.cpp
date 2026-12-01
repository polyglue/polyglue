#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace overloads::check {

class Directory final : public overloads::Directory {
   public:
    overloads::User find(uint64_t id) override { return {id, "by id"}; }
    overloads::User find(std::string name) override { return {name.size(), "by name"}; }
    overloads::User find() override { return {1, "first"}; }
    int32_t count(bool active) override { return active ? 10 : 0; }
    int32_t count(bool active, int32_t limit) override { return active ? limit : 0; }
    std::string tag(int32_t value) override { return "int32:" + std::to_string(value); }
    std::string tag(int64_t value) override { return "int64:" + std::to_string(value); }
};

}  // namespace overloads::check

using overloads::check::Directory;

// C++ keeps real overloads, and each call reaches the provider overload with the same signature.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<overloads::Directory>(std::make_unique<Directory>());
    CHECK(overloads::Directory::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto directory = overloads::Directory::connect(owner);
        CHECK(directory->find(uint64_t{7}).name == "by id" && directory->find(uint64_t{7}).id == 7);
        CHECK(directory->find(std::string("Bob")).name == "by name" && directory->find(std::string("Bob")).id == 3);
        CHECK(directory->find().name == "first");
        CHECK(directory->count(true) == 10 && directory->count(true, 4) == 4);
        CHECK(directory->tag(int32_t{5}) == "int32:5" && directory->tag(int64_t{5}) == "int64:5");
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ overloads passed");
}
