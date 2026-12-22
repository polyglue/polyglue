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

    static abi::Token create(abi::Token context, std::atomic<int>& destructions) {
        static const abi::AbiHeader table = {abi::abiVersion, sizeof(abi::AbiHeader)};
        static const abi::ContractId contract = {{52}};
        const abi::ProviderDescriptor descriptor = {{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &destructions, WeakProviderTest::destroy};
        abi::Token owner{};
        require(polyglue_provider_create(context, &descriptor, &owner, nullptr) == Status::Ok);
        return owner;
    }

    // An upgrade while an owner lives returns a new owner, and after the last owner it reports absence.
    static void verifyUpgradeAndExpiry(abi::Token context) {
        std::atomic<int> destructions{0};
        const auto owner = create(context, destructions);
        abi::Token weak{};
        abi::Token upgraded{};
        std::uint32_t present = 7;

        require(polyglue_provider_weaken(owner, &weak, nullptr) == Status::Ok);
        require(polyglue_weak_upgrade(weak, &upgraded, &present, nullptr) == Status::Ok && present == 1);
        abi::Token copy{};
        require(polyglue_weak_retain(weak, &copy, nullptr) == Status::Ok && polyglue_weak_release(copy, nullptr) == Status::Ok);
        require(polyglue_provider_release(owner, nullptr) == Status::Ok && destructions == 0);
        require(polyglue_provider_release(upgraded, nullptr) == Status::Ok && destructions == 1);
        require(polyglue_weak_upgrade(weak, &upgraded, &present, nullptr) == Status::Ok && present == 0);
        require(polyglue_weak_release(weak, nullptr) == Status::Ok);
        require(polyglue_weak_release(weak, nullptr) == Status::StaleHandle);
        require(polyglue_weak_upgrade(weak, &upgraded, &present, nullptr) == Status::StaleHandle);
    }

    // A token of another kind or origin is an error, never absence.
    static void verifyRejections(abi::Token context) {
        std::atomic<int> destructions{0};
        const auto owner = create(context, destructions);
        abi::Token weak{};
        abi::Token other{};
        std::uint32_t present = 0;

        require(polyglue_provider_weaken(owner, &weak, nullptr) == Status::Ok);
        require(polyglue_weak_upgrade(owner, &other, &present, nullptr) == Status::WrongHandleKind);
        require(polyglue_provider_weaken(weak, &other, nullptr) == Status::WrongHandleKind);
        require(polyglue_provider_release(weak, nullptr) == Status::WrongHandleKind);
        require(polyglue_weak_release(owner, nullptr) == Status::WrongHandleKind);

        auto forged = weak;
        forged.origin[0] ^= 1;
        require(polyglue_weak_upgrade(forged, &other, &present, nullptr) == Status::InvalidOrigin);
        require(polyglue_weak_upgrade(weak, nullptr, &present, nullptr) == Status::InvalidArgument);
        require(polyglue_weak_release(weak, nullptr) == Status::Ok);
        require(polyglue_provider_release(owner, nullptr) == Status::Ok && destructions == 1);
    }

    // Upgrades racing with the last release either keep the provider alive or see it gone, and never reach a destroyed provider.
    static void verifyRace(abi::Token context) {
        for (int round = 0; round < 50; ++round) {
            std::atomic<int> destructions{0};
            const auto owner = create(context, destructions);
            abi::Token weak{};
            require(polyglue_provider_weaken(owner, &weak, nullptr) == Status::Ok);
            std::atomic<bool> start{false};
            std::vector<std::jthread> workers;

            for (int index = 0; index < 4; ++index) {
                workers.emplace_back([&] {
                    while (!start) {
                        std::this_thread::yield();
                    }

                    for (int attempt = 0; attempt < 200; ++attempt) {
                        abi::Token upgraded{};
                        std::uint32_t present = 0;
                        require(polyglue_weak_upgrade(weak, &upgraded, &present, nullptr) == Status::Ok);

                        if (present == 1) {
                            require(destructions == 0);
                            require(polyglue_provider_release(upgraded, nullptr) == Status::Ok);
                        }
                    }
                });
            }

            start = true;
            require(polyglue_provider_release(owner, nullptr) == Status::Ok);
            workers.clear();
            require(destructions == 1);
            require(polyglue_weak_release(weak, nullptr) == Status::Ok);
        }
    }
};

}  // namespace polyglue::test

int main() {
    using polyglue::test::WeakProviderTest;

    polyglue::abi::Token context{};
    WeakProviderTest::require(polyglue_context_open(nullptr, &context, nullptr) == polyglue::Status::Ok);
    WeakProviderTest::verifyUpgradeAndExpiry(context);
    WeakProviderTest::verifyRejections(context);
    WeakProviderTest::verifyRace(context);
    WeakProviderTest::require(polyglue_context_close(context, nullptr) == polyglue::Status::Ok);
    WeakProviderTest::require(polyglue_context_release(context, nullptr) == polyglue::Status::Ok);
    return 0;
}
