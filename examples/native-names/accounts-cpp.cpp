#include "polyglue-native.hpp"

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

namespace {

class Store final : public names::AccountStore {
   public:
    names::Account fetchAccount(uint64_t accountId) override { return {accountId, "Ana"}; }
    names::Mode mode() override { return names::Mode::Enabled; }
};

}  // namespace

static_assert(names::kLimit == 4);

// An explicit C++ name replaces the policy name, while the IDL and the C ABI keep their own names.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::unique_ptr<names::AccountStore>(std::make_unique<Store>());
    CHECK(names::AccountStore::bind(context, implementation, &owner) == PG_OK);

    {
        const auto store = names::AccountStore::connect(owner);
        const auto account = store->fetchAccount(5);
        CHECK(account.userId == 5 && account.name == "Ana" && store->mode() == names::Mode::Enabled);
    }

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("C++ names passed");
}
