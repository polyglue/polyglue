#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <variant>
#include <vector>

#include <names/Account.hpp>
#include <names/AccountStore.hpp>
#include <names/Availability.hpp>
#include <names/Bridge.hpp>
#include <names/Constants.hpp>
#include <names/Conversion.hpp>
#include <names/Entry.hpp>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace names::check {

class Store final : public names::AccountStore {
   public:
    names::Account fetchAccount(uint64_t accountId) override { return {accountId, "Ana"}; }
    names::Availability availability() override { return names::Availability::Enabled; }
    names::Entry Entry(uint64_t id) override { return {names::Entry::Account{{id, "Bo"}}}; }
    names::Entry echo(names::Entry entry) override { return entry; }
};

class Conversion final : public names::Conversion {
   public:
    names::Entry convert(names::Account record) override { return {names::Entry::History{{record, record}}}; }
};

class Bridge final : public names::Bridge {
   public:
    std::vector<names::Entry> cross(std::shared_ptr<names::Conversion> conversion, names::Account record) override { return {conversion->convert(record), {names::Entry::Account{record}}}; }
};

}  // namespace names::check

using names::check::Bridge;
using names::check::Conversion;
using names::check::Store;

static_assert(names::kLimit == 4);

// An explicit C++ name replaces the policy name, while the IDL and the C ABI keep their own names.
int main() {
    polyglue::ServiceRegistry::set<names::AccountStore>(std::make_shared<Store>());
    polyglue::ServiceRegistry::set<names::Bridge>(std::make_shared<Bridge>());

    {
        const auto store = polyglue::ServiceRegistry::get<names::AccountStore>();
        const auto account = store->fetchAccount(5);
        CHECK(account.userId == 5 && account.name == "Ana" && store->availability() == names::Availability::Enabled);

        const auto entry = store->Entry(6);
        CHECK(std::get<names::Entry::Account>(store->echo(entry).value).value.userId == 6);
        const names::Entry availability{names::Entry::Availability{names::Availability::Paused}};
        CHECK(std::get<names::Entry::Availability>(store->echo(availability).value).value == names::Availability::Paused);
        const auto held = store->echo({names::Entry::AccountStore{store}});
        CHECK(std::get<names::Entry::AccountStore>(held.value).value->fetchAccount(7).userId == 7);

        const auto crossed = polyglue::ServiceRegistry::get<names::Bridge>()->cross(std::make_shared<Conversion>(), account);
        CHECK(crossed.size() == 2 && std::get<names::Entry::History>(crossed[0].value).value.size() == 2);
    }

    polyglue::ServiceRegistry::clear<names::Bridge>();
    polyglue::ServiceRegistry::clear<names::AccountStore>();
    std::puts("C++ names passed");
}
