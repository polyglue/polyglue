#include <polyglue/service.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <polyglue/host-attachment.hpp>
#include <thread>
#include <vector>

namespace polyglue::test {

// Two hosts of one app, such as the JVM and Swift, attach to the process runtime. Closing one takes only its own services, observations and objects with it.
class HostAttachmentTest {
   public:
#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{47}};
    static inline int destroys = 0;
    static inline int observerDestroys = 0;

    static void POLYGLUE_CALL destroy(void*) noexcept {
        ++destroys;
    }

    static void POLYGLUE_CALL ignore(void*) noexcept {}

    static void POLYGLUE_CALL destroyObserver(void*) noexcept {
        ++observerDestroys;
    }

    static std::uint8_t POLYGLUE_CALL anyThread(void*) noexcept {
        return 1;
    }

    static abi::ServiceKey key(const char* name, std::uint64_t size) {
        return {{reinterpret_cast<const std::uint8_t*>(name), size}, contract, sizeof(table)};
    }

    static Status bind(abi::Token scope, abi::Token& owner) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, destroy};
        return static_cast<Status>(polyglue_provider_create(scope, &descriptor, &owner, nullptr));
    }

    static void publish(detail::HostAttachment& host, abi::ServiceKey service) {
        abi::Token scope{};
        abi::Token owner{};
        CHECK(host.scope(nullptr, scope) == Status::Ok);
        CHECK(bind(scope, owner) == Status::Ok);
        CHECK(polyglue_service_set(service, owner, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
    }

    static bool present(abi::ServiceKey service) {
        std::uint8_t found = 0;
        CHECK(polyglue_service_contains(service, &found, nullptr) == Status::Ok);
        return found != 0;
    }

    static void testClosingOneHostLeavesTheOther() {
        detail::HostAttachment first(anyThread);
        detail::HostAttachment second(anyThread);
        const auto clock = key("host.Clock", 10);
        const auto store = key("host.Store", 10);
        CHECK(first.close(0) == Status::Ok);
        publish(first, clock);
        publish(second, store);

        abi::Token scope{};
        abi::Token observation{};
        int data = 0;
        abi::Notification notification{&data, ignore, destroyObserver};
        CHECK(first.scope(nullptr, scope) == Status::Ok);
        CHECK(polyglue_service_observe(scope, store, &notification, &observation, nullptr) == Status::Ok);

        CHECK(first.close(0) == Status::Ok);
        CHECK(!present(clock) && present(store) && destroys == 1 && observerDestroys == 1);

        // The host still holds its observation handle, and closing it later is harmless.
        CHECK(polyglue_service_observation_close(observation, nullptr) == Status::Ok && observerDestroys == 1);
        CHECK(second.close(0) == Status::Ok && !present(store) && destroys == 2);
    }

    static void testHeldObjectKeepsTheHostClosingUntilItsRelease() {
        detail::HostAttachment host(anyThread);
        abi::Token scope{};
        abi::Token owner{};
        abi::Token late{};
        CHECK(host.scope(nullptr, scope) == Status::Ok && bind(scope, owner) == Status::Ok);
        CHECK(host.close(0) == Status::DrainPending);

        abi::Token closing{};
        CHECK(host.scope(nullptr, closing) == Status::Ok && closing.ticket == scope.ticket);
        CHECK(bind(closing, late) == Status::ClosedAttachment);

        std::thread releasing([owner] { CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok); });
        CHECK(host.close(10000) == Status::Ok);
        releasing.join();

        // A use after the close attaches again, and nothing reaches the closed attachment.
        abi::Token reopened{};
        CHECK(host.scope(nullptr, reopened) == Status::Ok && reopened.ticket != scope.ticket);
        CHECK(bind(scope, late) == Status::ClosedAttachment);
        CHECK(bind(reopened, late) == Status::Ok && polyglue_provider_release(late, nullptr) == Status::Ok);
        CHECK(host.close(0) == Status::Ok);
    }

    static void testClosingInsideAnAdmittedCallNeverWaitsForItself() {
        detail::HostAttachment host(anyThread);
        abi::Token scope{};
        abi::Token owner{};
        CHECK(host.scope(nullptr, scope) == Status::Ok && bind(scope, owner) == Status::Ok);
        const auto before = destroys;
        abi::ProviderCall call{};
        abi::ProviderCall rejected{};
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == Status::Ok);

        // The call that closes is the work the close waits for, so the close ends at its time limit and the call keeps its provider.
        CHECK(host.close(20) == Status::DrainPending);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &rejected, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok && destroys == before);
        CHECK(host.close(0) == Status::DrainPending);

        CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok && destroys == before + 1);
        CHECK(host.close(0) == Status::Ok);
    }

    static void testThreadsCloseTheSameHostTogether() {
        for (int round = 0; round < 200; ++round) {
            detail::HostAttachment host(anyThread);
            abi::Token scope{};
            CHECK(host.scope(nullptr, scope) == Status::Ok);
            std::vector<std::thread> closers;

            for (int index = 0; index < 4; ++index) {
                closers.emplace_back([&host] { CHECK(host.close(1000) == Status::Ok); });
            }

            for (auto& closer : closers) {
                closer.join();
            }
        }
    }
};

}  // namespace polyglue::test

int main() {
    using polyglue::test::HostAttachmentTest;
    HostAttachmentTest::testClosingOneHostLeavesTheOther();
    HostAttachmentTest::testHeldObjectKeepsTheHostClosingUntilItsRelease();
    HostAttachmentTest::testClosingInsideAnAdmittedCallNeverWaitsForItself();
    HostAttachmentTest::testThreadsCloseTheSameHostTogether();
}
