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

namespace names::check {

class Store final : public names::AccountStore {
   public:
    names::Account fetchAccount(uint64_t accountId) override { return {accountId, "Ana"}; }
    names::Mode mode() override { return names::Mode::Enabled; }
};

}  // namespace names::check

using names::check::Store;

static_assert(names::kLimit == 4);

// An explicit C++ name replaces the policy name, while the IDL and the C ABI keep their own names.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<names::AccountStore>(std::make_unique<Store>());
    CHECK(names::AccountStore::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto store = names::AccountStore::connect(owner);
        const auto account = store->fetchAccount(5);
        CHECK(account.userId == 5 && account.name == "Ana" && store->mode() == names::Mode::Enabled);
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ names passed");
}
