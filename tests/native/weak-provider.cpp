#include <polyglue/abi.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <thread>
#include <vector>

namespace polyglue::test {

class WeakProviderTest {
   public:
    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static polyglue_token create(polyglue_token context, std::atomic<int>& destructions) {
        static const polyglue_abi_header table = {POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
        static const polyglue_contract_id contract = {{52}};
        const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &destructions, WeakProviderTest::destroy};
        polyglue_token owner{};
        require(polyglue_provider_create(context, &descriptor, &owner) == POLYGLUE_OK);
        return owner;
    }

    // An upgrade while an owner lives returns a new owner, and after the last owner it reports absence.
    static void verifyUpgradeAndExpiry(polyglue_token context) {
        std::atomic<int> destructions{0};
        const auto owner = create(context, destructions);
        polyglue_token weak{};
        polyglue_token upgraded{};
        std::uint32_t present = 7;

        require(polyglue_provider_weaken(owner, &weak) == POLYGLUE_OK);
        require(polyglue_weak_upgrade(weak, &upgraded, &present) == POLYGLUE_OK && present == 1);
        polyglue_token copy{};
        require(polyglue_weak_retain(weak, &copy) == POLYGLUE_OK && polyglue_weak_release(copy) == POLYGLUE_OK);
        require(polyglue_provider_release(owner) == POLYGLUE_OK && destructions == 0);
        require(polyglue_provider_release(upgraded) == POLYGLUE_OK && destructions == 1);
        require(polyglue_weak_upgrade(weak, &upgraded, &present) == POLYGLUE_OK && present == 0);
        require(polyglue_weak_release(weak) == POLYGLUE_OK);
        require(polyglue_weak_release(weak) == POLYGLUE_STALE_HANDLE);
        require(polyglue_weak_upgrade(weak, &upgraded, &present) == POLYGLUE_STALE_HANDLE);
    }

    // A token of another kind or origin is an error, never absence.
    static void verifyRejections(polyglue_token context) {
        std::atomic<int> destructions{0};
        const auto owner = create(context, destructions);
        polyglue_token weak{};
        polyglue_token other{};
        std::uint32_t present = 0;

        require(polyglue_provider_weaken(owner, &weak) == POLYGLUE_OK);
        require(polyglue_weak_upgrade(owner, &other, &present) == POLYGLUE_WRONG_HANDLE_KIND);
        require(polyglue_provider_weaken(weak, &other) == POLYGLUE_WRONG_HANDLE_KIND);
        require(polyglue_provider_release(weak) == POLYGLUE_WRONG_HANDLE_KIND);
        require(polyglue_weak_release(owner) == POLYGLUE_WRONG_HANDLE_KIND);

        auto forged = weak;
        forged.origin[0] ^= 1;
        require(polyglue_weak_upgrade(forged, &other, &present) == POLYGLUE_INVALID_ORIGIN);
        require(polyglue_weak_upgrade(weak, nullptr, &present) == POLYGLUE_INVALID_ARGUMENT);
        require(polyglue_weak_release(weak) == POLYGLUE_OK);
        require(polyglue_provider_release(owner) == POLYGLUE_OK && destructions == 1);
    }

    // Upgrades racing with the last release either keep the provider alive or see it gone, and never reach a destroyed provider.
    static void verifyRace(polyglue_token context) {
        for (int round = 0; round < 50; ++round) {
            std::atomic<int> destructions{0};
            const auto owner = create(context, destructions);
            polyglue_token weak{};
            require(polyglue_provider_weaken(owner, &weak) == POLYGLUE_OK);
            std::atomic<bool> start{false};
            std::vector<std::jthread> workers;

            for (int index = 0; index < 4; ++index) {
                workers.emplace_back([&] {
                    while (!start) {
                        std::this_thread::yield();
                    }

                    for (int attempt = 0; attempt < 200; ++attempt) {
                        polyglue_token upgraded{};
                        std::uint32_t present = 0;
                        require(polyglue_weak_upgrade(weak, &upgraded, &present) == POLYGLUE_OK);

                        if (present == 1) {
                            require(destructions == 0);
                            require(polyglue_provider_release(upgraded) == POLYGLUE_OK);
                        }
                    }
                });
            }

            start = true;
            require(polyglue_provider_release(owner) == POLYGLUE_OK);
            workers.clear();
            require(destructions == 1);
            require(polyglue_weak_release(weak) == POLYGLUE_OK);
        }
    }
};

}  // namespace polyglue::test

int main() {
    using polyglue::test::WeakProviderTest;

    polyglue_token context{};
    WeakProviderTest::require(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
    WeakProviderTest::verifyUpgradeAndExpiry(context);
    WeakProviderTest::verifyRejections(context);
    WeakProviderTest::verifyRace(context);
    WeakProviderTest::require(polyglue_context_close(context) == POLYGLUE_OK);
    WeakProviderTest::require(polyglue_context_release(context) == POLYGLUE_OK);
    return 0;
}
