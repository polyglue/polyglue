#include "garden.hpp"

#include <polyglue/service-registry.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace garden::check {

class Garden final : public garden::Garden {
   public:
    int32_t count(garden::Branch branch) override {
        int32_t total = 1;

        for (auto& child : branch.children) {
            total += count(std::move(child));
        }

        return total;
    }

    // A branch named "bad" comes back with invalid UTF-8 two levels down, so the copy fails after part of the tree crossed.
    garden::Branch graft(garden::Branch branch) override {
        if (branch.name == "bad") {
            branch.children = {{"fine", {}}, {"branch", {{std::string(1, static_cast<char>(0xff)), {}}}}};
        }

        return branch;
    }

    garden::Forest plant(garden::Forest forest) override { return forest; }
};

}  // namespace garden::check

// Records that list themselves, directly and through other records, cross the C ABI in both directions.
int main() {
    polyglue::ServiceRegistry::set<garden::Garden>(std::make_shared<garden::check::Garden>());

    {
        const auto garden = polyglue::ServiceRegistry::get<garden::Garden>();
        const garden::Branch root{"r", {{"m", {{"a", {}}, {"b", {}}}}}};
        CHECK(garden->count(root) == 4);

        const auto copy = garden->graft(root);
        CHECK(copy.name == "r" && copy.children.size() == 1 && copy.children[0].children[1].name == "b");

        try {
            (void)garden->graft({"bad", {}});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidDescriptor);
        }

        const garden::Forest grove{{{root, {}}}};
        const garden::Forest forest{{{{"top", {}}, {grove, grove}}}};
        const auto planted = garden->plant(forest);
        CHECK(planted.trees.size() == 1 && planted.trees[0].groves.size() == 2 && planted.trees[0].groves[1].trees[0].root.children[0].children[0].name == "a");
    }

    polyglue::ServiceRegistry::clear<garden::Garden>();
    std::puts("C++ recursive records passed");
}
