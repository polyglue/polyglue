#include "names.hpp"

#include <polyglue/service-registry.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>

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
};

}  // namespace names::check

using names::check::Store;

static_assert(names::kLimit == 4);

// An explicit C++ name replaces the policy name, while the IDL and the C ABI keep their own names.
int main() {
    polyglue::ServiceRegistry::set<names::AccountStore>(std::make_shared<Store>());

    {
        const auto store = polyglue::ServiceRegistry::get<names::AccountStore>();
        const auto account = store->fetchAccount(5);
        CHECK(account.userId == 5 && account.name == "Ana" && store->availability() == names::Availability::Enabled);
    }

    polyglue::ServiceRegistry::clear<names::AccountStore>();
    std::puts("C++ names passed");
}
