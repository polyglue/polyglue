#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ledger/Entry.hpp>
#include <ledger/Ledger.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <set>
#include <string>
#include <utility>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace ledger::check {

class Ledger final : public ledger::Ledger {
   public:
    polyglue::Uuid echo(polyglue::Uuid id) override { return id; }

    ledger::Entry entry(ledger::Entry entry) override { return entry; }

    std::optional<polyglue::Uuid> maybe(std::optional<polyglue::Uuid> id) override { return id; }

    std::set<polyglue::Uuid> keys(std::vector<ledger::Entry> entries) override {
        std::set<polyglue::Uuid> ids;

        for (const auto& item : entries) {
            ids.insert(item.id);
            ids.insert(item.tags.begin(), item.tags.end());
        }

        return ids;
    }
};

class Texts {
   public:
    static polyglue::Uuid parse(const char* text) {
        const auto parsed = polyglue::Uuid::parse(text);
        CHECK(parsed.has_value());
        return *parsed;
    }
};

}  // namespace ledger::check

// A uuid keeps its 16 network-order bytes through the C ABI in both directions, and its text form is checked at the C++ boundary.
int main() {
    const auto first = ledger::check::Texts::parse("123E4567-e89b-12d3-a456-426614174000");
    CHECK(first.bytes()[0] == 0x12 && first.bytes()[15] == 0x00 && first.string() == "123e4567-e89b-12d3-a456-426614174000");

    for (const char* invalid : {"", "123e4567e89b12d3a456426614174000", "123e4567-e89b-12d3-a456-42661417400g", "{123e4567-e89b-12d3-a456-426614174000}", "123e4567-e89b-12d3-a456_426614174000"}) {
        CHECK(!polyglue::Uuid::parse(invalid).has_value());
    }

    polyglue::ServiceRegistry::set<ledger::Ledger>(std::make_shared<ledger::check::Ledger>());

    {
        const auto ledger = polyglue::ServiceRegistry::get<ledger::Ledger>();
        const auto last = ledger::check::Texts::parse("ffffffff-ffff-ffff-ffff-fffffffffffe");
        CHECK(ledger->echo(first) == first && ledger->echo(last) == last);

        const ledger::Entry value{first, last, {first, last}, {{last, -1}, {first, 2}}};
        const auto copy = ledger->entry(value);
        CHECK(copy.id == first && copy.parent == last && copy.tags.size() == 2 && copy.balances.at(last) == -1);

        CHECK(!ledger->maybe(std::nullopt).has_value() && ledger->maybe(first) == first);

        const auto ids = ledger->keys({value, {last, std::nullopt, {}, {}}});
        CHECK(ids.size() == 2 && *ids.begin() == first && *ids.rbegin() == last);
    }

    polyglue::ServiceRegistry::clear<ledger::Ledger>();
    std::puts("C++ uuid passed");
}
