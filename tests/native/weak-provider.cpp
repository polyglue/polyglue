#include <polyglue/abi.h>
#include <polyglue/executor.h>
#include <polyglue/service.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <string>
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

    static constexpr abi::AbiHeader table = {abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract = {{52}};
    static inline std::atomic<int> createdDestructions{0};

    static abi::ServiceKey key(const std::string& name) {
        return {{reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}, contract, sizeof(table)};
    }

    static abi::Token service(const std::string& name) {
        abi::Token reference{};
        require(polyglue_service_get(key(name), &reference, nullptr) == Status::Ok);
        return reference;
    }

    // Publishes an implementation that only its slot keeps alive.
    static void publish(abi::Token scope, const std::string& name, std::atomic<int>& destructions) {
        const auto owner = create(scope, destructions);
        require(polyglue_service_set(key(name), owner, nullptr) == Status::Ok && polyglue_provider_release(owner, nullptr) == Status::Ok);
    }

    // Upgrades the weak reference, calls the implementation it names and checks which one answered.
    static void reaches(abi::Token weak, const std::atomic<int>& destructions) {
        abi::Token owner{};
        abi::ProviderCall call{};
        std::uint32_t present = 0;
        require(polyglue_weak_upgrade(weak, &owner, &present, nullptr) == Status::Ok && present == 1);
        require(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == Status::Ok && call.cookie == &destructions);
        require(polyglue_provider_leave(call.pin, nullptr) == Status::Ok && polyglue_provider_release(owner, nullptr) == Status::Ok);
    }

    static void expired(abi::Token weak) {
        abi::Token owner{};
        std::uint32_t present = 1;
        require(polyglue_weak_upgrade(weak, &owner, &present, nullptr) == Status::Ok && present == 0);
        require(polyglue_weak_release(weak, nullptr) == Status::Ok);
    }

    // A weak reference taken through a service names the implementation of that moment, stays on it after a replacement and keeps it no longer than its owners do.
    static void verifyService(abi::Token scope, const std::string& name) {
        std::atomic<int> first{0};
        std::atomic<int> second{0};
        const auto reference = service(name);
        abi::Token weak{};
        abi::Token later{};
        require(polyglue_provider_weaken(reference, &weak, nullptr) == Status::MissingService && weak.ticket == 0);

        publish(scope, name, first);
        require(polyglue_provider_weaken(reference, &weak, nullptr) == Status::Ok);
        reaches(weak, first);

        publish(scope, name, second);
        require(first == 1);
        expired(weak);
        require(polyglue_provider_weaken(reference, &later, nullptr) == Status::Ok);
        reaches(later, second);

        require(polyglue_service_clear(key(name), nullptr) == Status::Ok && second == 1);
        expired(later);
        require(polyglue_provider_weaken(reference, &weak, nullptr) == Status::MissingService);
        require(polyglue_provider_release(reference, nullptr) == Status::Ok);
        require(polyglue_provider_weaken(reference, &weak, nullptr) == Status::StaleHandle);
    }

    static std::uint8_t POLYGLUE_CALL current(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL refuse(void*, abi::Task) {
        return Status::SchedulerRejected;
    }

    // An implementation owned by a host attachment behaves the same, and its attachment drains while weak references to it remain.
    static void verifyHostedService(abi::Token context) {
        const abi::Executor executor = {{abi::abiVersion, sizeof(abi::Executor)}, nullptr, current, refuse, nullptr};
        const std::string name = "weak.Hosted";
        std::atomic<int> destructions{0};
        abi::Token attachment{};
        abi::Token weak{};
        require(polyglue_context_attach(context, &executor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok);
        verifyService(attachment, name);

        const auto reference = service(name);
        publish(attachment, name, destructions);
        require(polyglue_provider_weaken(reference, &weak, nullptr) == Status::Ok);
        reaches(weak, destructions);
        require(polyglue_attachment_close(attachment, nullptr) == Status::Ok && destructions == 1);
        require(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        expired(weak);
        require(polyglue_provider_release(reference, nullptr) == Status::Ok);
    }

    static abi::Status POLYGLUE_CALL createService(abi::ErrorDetails**) {
        abi::Token context{};
        require(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        publish(context, "weak.Created", createdDestructions);
        return Status::Ok;
    }

    static abi::Status POLYGLUE_CALL failService(abi::ErrorDetails**) {
        return Status::ProviderFailed;
    }

    // Weakening the empty slot of a named implementation creates it like a call does, and a failed creation gives the status a call gives.
    static void verifyCreatedService() {
        const std::string implementation = "app.Implementation";
        const abi::BytesView text = {reinterpret_cast<const std::uint8_t*>(implementation.data()), implementation.size()};
        abi::Token weak{};
        require(polyglue_service_declare_function(key("weak.Created"), abi::serviceLanguageSwift, text, createService, nullptr, nullptr) == Status::Ok);
        require(polyglue_service_declare_function(key("weak.Failing"), abi::serviceLanguageSwift, text, failService, nullptr, nullptr) == Status::Ok);

        const auto created = service("weak.Created");
        require(polyglue_provider_weaken(created, &weak, nullptr) == Status::Ok);
        reaches(weak, createdDestructions);
        require(polyglue_service_clear(key("weak.Created"), nullptr) == Status::Ok && createdDestructions == 1);
        expired(weak);
        require(polyglue_provider_release(created, nullptr) == Status::Ok);

        const auto failing = service("weak.Failing");
        require(polyglue_provider_weaken(failing, &weak, nullptr) == Status::ProviderFailed);
        require(polyglue_provider_weaken(failing, &weak, nullptr) == Status::MissingService);
        require(polyglue_provider_release(failing, nullptr) == Status::Ok);
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static abi::Token create(abi::Token context, std::atomic<int>& destructions) {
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
    polyglue::abi::Token process{};
    WeakProviderTest::require(polyglue_runtime_context(&process, nullptr) == polyglue::Status::Ok);
    WeakProviderTest::verifyService(process, "weak.Native");
    WeakProviderTest::verifyHostedService(process);
    WeakProviderTest::verifyCreatedService();
    WeakProviderTest::require(polyglue_context_close(context, nullptr) == polyglue::Status::Ok);
    WeakProviderTest::require(polyglue_context_release(context, nullptr) == polyglue::Status::Ok);
    return 0;
}
