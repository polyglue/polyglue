#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <inventory/Category.hpp>
#include <inventory/Inventory.hpp>
#include <inventory/Item.hpp>
#include <inventory/Stock.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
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

    std::vector<std::set<int32_t>> split(std::vector<std::set<int32_t>> groups) override { return {groups.rbegin(), groups.rend()}; }

    std::vector<std::map<std::string, int32_t>> tables(std::vector<std::map<std::string, int32_t>> rows) override { return {rows.rbegin(), rows.rend()}; }

    std::vector<polyglue::Uuid> serials(std::vector<polyglue::Uuid> ids) override { return {ids.rbegin(), ids.rend()}; }
};

}  // namespace inventory::check

using inventory::check::Inventory;

// Sets and maps cross as distinct keys, and text keys compare by exact bytes without normalization.
int main() {
    polyglue::ServiceRegistry::set<inventory::Inventory>(std::make_shared<Inventory>());

    {
        const auto client = polyglue::ServiceRegistry::get<inventory::Inventory>();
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

        // Lists of sets and maps keep their order, and each element keeps its own keys.
        CHECK(client->split({{1, 2}, {}, {2}}) == (std::vector<std::set<int32_t>>{{2}, {}, {1, 2}}));
        CHECK(client->tables({{{"a", 1}}, {{"a", 2}, {"b", 3}}}) == (std::vector<std::map<std::string, int32_t>>{{{"a", 2}, {"b", 3}}, {{"a", 1}}}));
        CHECK(client->split({}).empty());

        // A list of uuid values keeps duplicates and order, unlike a set.
        const auto first = polyglue::Uuid::parse("123e4567-e89b-12d3-a456-426614174000").value();
        const auto last = polyglue::Uuid::parse("ffffffff-ffff-ffff-ffff-fffffffffffe").value();
        CHECK(client->serials({first, last, first}) == (std::vector<polyglue::Uuid>{first, last, first}) && client->serials({first, last}) == (std::vector<polyglue::Uuid>{last, first}));
        CHECK(client->serials({}).empty());
    }

    polyglue::ServiceRegistry::clear<inventory::Inventory>();
    std::puts("C++ sets and maps passed");
}
