#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using inventory::Category;

namespace inventory::check {

class Inventory final : public inventory::Inventory {
   public:
    inventory::Stock echo(inventory::Stock stock) override { return stock; }
    std::set<int64_t> codes(std::set<int64_t> values) override { return values; }

    std::map<Category, std::vector<std::string>> group(std::vector<std::string> names) override {
        std::map<Category, std::vector<std::string>> groups;

        for (const auto& name : names) {
            groups[name.starts_with("f") ? Category::Food : Category::Tool].push_back(name);
        }

        return groups;
    }

    std::map<std::string, std::optional<int32_t>> lookup(std::set<std::string> names) override {
        std::map<std::string, std::optional<int32_t>> found;

        for (const auto& name : names) {
            found.emplace(name, name == "hammer" ? std::optional<int32_t>(3) : std::nullopt);
        }

        return found;
    }
};

}  // namespace inventory::check

using inventory::check::Inventory;

// Sets and maps cross as distinct keys, and text keys compare by exact bytes without normalization.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<inventory::Inventory>(std::make_unique<Inventory>());
    CHECK(inventory::Inventory::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto client = inventory::Inventory::connect(owner);
        const std::set<std::string> accents{"\xc3\xa9", "e\xcc\x81"};
        const inventory::Stock stock{{{"apples", 3}, {"", 0}}, {{7, inventory::Item{"saw", accents}}, {1, inventory::Item{"nail", {}}}}, {Category::Tool, Category::Food}, {true, false}};
        const auto copy = client->echo(stock);
        CHECK(copy.counts == stock.counts && copy.categories == stock.categories && copy.switches == stock.switches);
        CHECK(copy.items.size() == 2 && copy.items.at(7).name == "saw" && copy.items.at(7).tags == accents && copy.items.at(1).tags.empty());

        const std::set<int64_t> codes{INT64_MIN, -1, 0, INT64_MAX};
        CHECK(client->codes(codes) == codes && client->codes({}).empty());

        const auto groups = client->group({"fig", "drill", "fish"});
        CHECK(groups.size() == 2 && groups.at(Category::Food) == (std::vector<std::string>{"fig", "fish"}) && groups.at(Category::Tool) == (std::vector<std::string>{"drill"}));

        const auto found = client->lookup({"hammer", "glue"});
        CHECK(found.size() == 2 && found.at("hammer") == 3 && !found.at("glue"));
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ sets and maps passed");
}
