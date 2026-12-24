#include <polyglue/async.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <polyglue/host-attachment.hpp>
#include <thread>

namespace polyglue::test {

// A host that closed keeps handles to the objects of other hosts. None of them reaches a provider again, and each one can still be released.
class CallerAttachmentTest {
   public:
#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{53}};
    static inline int destroys = 0;
    static inline int demands = 0;

    static void POLYGLUE_CALL destroy(void*) noexcept {
        ++destroys;
    }

    static void POLYGLUE_CALL demand(void*) noexcept {
        ++demands;
    }

    static void POLYGLUE_CALL count(void* calls) noexcept {
        ++*static_cast<int*>(calls);
    }

    static void POLYGLUE_CALL ignore(void*) noexcept {}

    static std::uint8_t POLYGLUE_CALL anyThread(void*) noexcept {
        return 1;
    }

    static abi::Status POLYGLUE_CALL begin(const abi::AsyncInvocation*) noexcept {
        std::abort();
    }

    static abi::ServiceKey key() {
        static constexpr char name[] = "caller.Clock";
        return {{reinterpret_cast<const std::uint8_t*>(name), sizeof(name) - 1}, contract, sizeof(table)};
    }

    static abi::Token scope(detail::HostAttachment& host) {
        abi::Token token{};
        CHECK(host.scope(nullptr, token) == Status::Ok);
        return token;
    }

    static abi::Token bind(abi::Token scope) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, destroy};
        abi::Token owner{};
        CHECK(polyglue_provider_create(scope, &descriptor, &owner, nullptr) == Status::Ok);
        return owner;
    }

    static abi::Token retain(abi::Token owner) {
        abi::Token copy{};
        CHECK(polyglue_provider_retain(owner, &copy, nullptr) == Status::Ok);
        return copy;
    }

    static Status enter(abi::Token owner) {
        abi::ProviderCall call{};
        const auto status = static_cast<Status>(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr));

        if (status == Status::Ok) {
            CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok);
        }

        return status;
    }

    static Status prepare(abi::Token owner) {
        abi::Token context{};
        abi::Token prepared{};
        abi::AsyncPayload arguments{};
        CHECK(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        const auto status = static_cast<Status>(polyglue_async_prepare(context, owner, contract, sizeof(table), contract, begin, &arguments, &prepared, nullptr));

        if (status == Status::Ok) {
            CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        }

        return status;
    }

    static void hold(abi::Token holder, abi::Token ticket) {
        CHECK(polyglue_attachment_hold(holder, ticket, nullptr) == Status::Ok);
    }

    static void testClosedCallerReachesNoProvider() {
        detail::HostAttachment provider(anyThread);
        detail::HostAttachment caller(anyThread);
        const auto original = bind(scope(provider));
        const auto holder = scope(caller);
        CHECK(polyglue_service_set(key(), original, nullptr) == Status::Ok);

        const auto proxy = retain(original);
        abi::Token service{};
        abi::Token lease{};
        abi::Token weak{};
        CHECK(polyglue_service_get(key(), &service, nullptr) == Status::Ok);
        CHECK(polyglue_provider_lease(original, 0, &lease, nullptr) == Status::Ok);
        CHECK(polyglue_provider_weaken(original, &weak, nullptr) == Status::Ok);

        for (const auto ticket : {proxy, service, lease, weak}) {
            hold(holder, ticket);
            hold(holder, ticket);
        }

        CHECK(enter(proxy) == Status::Ok && enter(service) == Status::Ok && enter(lease) == Status::Ok && prepare(proxy) == Status::Ok && prepare(service) == Status::Ok);
        CHECK(caller.close(0) == Status::Ok);

        for (const auto ticket : {proxy, service, lease}) {
            CHECK(enter(ticket) == Status::ClosedAttachment);
            CHECK(polyglue_provider_supports(ticket, contract, sizeof(table), nullptr) == Status::ClosedAttachment);
        }

        for (const auto ticket : {proxy, service}) {
            abi::Token derived{};
            abi::Token reference{};
            CHECK(prepare(ticket) == Status::ClosedAttachment);
            CHECK(polyglue_provider_retain(ticket, &derived, nullptr) == Status::ClosedAttachment);
            CHECK(polyglue_provider_lease(ticket, 0, &derived, nullptr) == Status::ClosedAttachment);
            CHECK(polyglue_provider_weaken(ticket, &derived, nullptr) == Status::ClosedAttachment);
            CHECK(polyglue_context_reference(ticket, &reference, nullptr) == Status::ClosedAttachment);
        }

        abi::Token upgraded{};
        std::uint32_t present = 0;
        CHECK(polyglue_weak_upgrade(weak, &upgraded, &present, nullptr) == Status::ClosedAttachment && present == 0);
        CHECK(polyglue_weak_retain(weak, &upgraded, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_service_set(key(), proxy, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_transfer_create(proxy, scope(caller), &upgraded, nullptr) == Status::ClosedAttachment);

        // A use after the close opens another attachment, which never revives the tickets of the closed one.
        CHECK(polyglue_attachment_hold(scope(caller), proxy, nullptr) == Status::ClosedAttachment);
        const auto later = retain(original);
        hold(scope(caller), later);
        CHECK(enter(later) == Status::Ok);

        for (const auto ticket : {proxy, service, lease, later}) {
            CHECK(polyglue_provider_release(ticket, nullptr) == Status::Ok || polyglue_provider_revoke(ticket, nullptr) == Status::Ok);
        }

        CHECK(polyglue_weak_release(weak, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(original, nullptr) == Status::Ok && destroys == 0);
        CHECK(caller.close(0) == Status::Ok && provider.close(0) == Status::Ok && destroys == 1);
    }

    static void testClosedCallerDemandsNoItems() {
        detail::HostAttachment caller(anyThread);
        abi::Token context{};
        abi::Token producer{};
        abi::Token source{};
        abi::Token other{};
        abi::Token subscription{};
        abi::StreamEvent event{};
        abi::Notification watch{&demands, demand, ignore};
        abi::Notification ready{&demands, ignore, ignore};
        CHECK(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        CHECK(polyglue_stream_create(context, 4, &producer, &source, nullptr) == Status::Ok);
        CHECK(polyglue_stream_subscribe(source, &subscription, nullptr) == Status::Ok);
        hold(scope(caller), source);
        hold(scope(caller), subscription);
        CHECK(polyglue_stream_producer_watch(producer, &watch, nullptr) == Status::Ok);
        // The producer learns at the close that nobody reads any more.
        const auto before = demands;
        CHECK(caller.close(0) == Status::Ok && demands == before + 1);

        CHECK(polyglue_stream_subscribe(source, &other, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_stream_request(subscription, 1, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_stream_take(subscription, &event, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_stream_watch(subscription, &ready, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_stream_cancel(subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_release(subscription, nullptr) == Status::Ok && polyglue_stream_release(source, nullptr) == Status::Ok);
        CHECK(polyglue_stream_release(producer, nullptr) == Status::Ok);
    }

    // A reader that already waits when its host closes wakes with the reason, and the producer learns that nobody reads.
    static void testCloseEndsWaitingReaders() {
        detail::HostAttachment caller(anyThread);
        detail::HostAttachment other(anyThread);
        abi::Token context{};
        abi::Token producers[2]{};
        abi::Token subscriptions[2]{};
        abi::StreamEvent event{};
        CHECK(polyglue_runtime_context(&context, nullptr) == Status::Ok);

        for (std::size_t index = 0; index < 2; ++index) {
            abi::Token source{};
            CHECK(polyglue_stream_create(context, 4, &producers[index], &source, nullptr) == Status::Ok);
            CHECK(polyglue_stream_subscribe(source, &subscriptions[index], nullptr) == Status::Ok);
            CHECK(polyglue_stream_release(source, nullptr) == Status::Ok);
            hold(scope(index == 0 ? caller : other), subscriptions[index]);
            CHECK(polyglue_stream_request(subscriptions[index], 1, nullptr) == Status::Ok);
        }

        int woken = 0;
        int kept = 0;
        int cancelled = 0;
        abi::Notification ready{&woken, count, ignore};
        abi::Notification open{&kept, count, ignore};
        abi::Notification stopped{&cancelled, count, ignore};
        CHECK(polyglue_stream_watch(subscriptions[0], &ready, nullptr) == Status::Ok);
        CHECK(polyglue_stream_watch(subscriptions[1], &open, nullptr) == Status::Ok);
        CHECK(polyglue_stream_producer_cancel_watch(producers[0], &stopped, nullptr) == Status::Ok);
        CHECK(woken == 0 && kept == 0 && cancelled == 0);

        CHECK(caller.close(0) == Status::Ok);
        CHECK(woken == 1 && cancelled == 1 && kept == 0);
        CHECK(polyglue_stream_take(subscriptions[0], &event, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_stream_take(subscriptions[1], &event, nullptr) == Status::NotReady);
        CHECK(polyglue_stream_cancel(subscriptions[0], nullptr) == Status::Ok);

        for (std::size_t index = 0; index < 2; ++index) {
            CHECK(polyglue_stream_release(subscriptions[index], nullptr) == Status::Ok);
            CHECK(polyglue_stream_release(producers[index], nullptr) == Status::Ok);
        }

        CHECK(other.close(0) == Status::Ok);
    }

    static void testForeignAttachmentNeverHolds() {
        detail::HostAttachment first(anyThread);
        detail::HostAttachment second(anyThread);
        abi::Token context{};
        abi::Token attachment{};
        const auto owner = bind(scope(first));
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, anyThread, [](void*, abi::Task) noexcept -> abi::Status { return Status::SchedulerRejected; }, nullptr};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);

        // An attachment of another context, another host and another core each fail, and the ticket keeps its holder.
        CHECK(polyglue_attachment_hold(attachment, owner, nullptr) == Status::InvalidOrigin);
        hold(scope(first), owner);
        CHECK(polyglue_attachment_hold(scope(second), owner, nullptr) == Status::InvalidOrigin);
        auto foreign = scope(second);
        ++foreign.origin[0];
        CHECK(polyglue_attachment_hold(foreign, owner, nullptr) == Status::InvalidOrigin);
        CHECK(polyglue_attachment_hold(owner, owner, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_attachment_hold(scope(first), context, nullptr) == Status::WrongHandleKind);
        CHECK(enter(owner) == Status::Ok);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_hold(scope(first), owner, nullptr) == Status::StaleHandle);

        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::Ok && polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_hold(attachment, owner, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
        CHECK(first.close(0) == Status::Ok && second.close(0) == Status::Ok);
    }

    // C and C++ code shares one attachment that opens on its first use and closes alone.
    static void testNativeCodeClosesAlone() {
        abi::Token attachment{};
        abi::Token again{};
        CHECK(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok);
        CHECK(polyglue_runtime_attachment(&attachment, nullptr) == Status::Ok);
        CHECK(polyglue_runtime_attachment(&again, nullptr) == Status::Ok && again.ticket == attachment.ticket);
        const auto owner = bind(attachment);
        CHECK(polyglue_service_set(key(), owner, nullptr) == Status::Ok);
        CHECK(polyglue_runtime_attachment_close(0, nullptr) == Status::DrainPending);

        std::uint8_t present = 1;
        CHECK(polyglue_service_contains(key(), &present, nullptr) == Status::Ok && present == 0);
        CHECK(enter(owner) == Status::ClosedAttachment);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok);
        CHECK(polyglue_runtime_attachment(&again, nullptr) == Status::Ok && again.ticket != attachment.ticket);
        CHECK(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok);
    }

    // A call either enters before the close or fails, and no call enters after the close returned.
    static void testCloseRacesCalls() {
        for (int round = 0; round < 200; ++round) {
            detail::HostAttachment provider(anyThread);
            detail::HostAttachment caller(anyThread);
            const auto owner = bind(scope(provider));
            const auto proxy = retain(owner);
            hold(scope(caller), proxy);
            std::atomic<bool> closed{false};

            std::thread calling([&] {
                for (;;) {
                    const auto after = closed.load(std::memory_order_acquire);
                    const auto status = enter(proxy);
                    CHECK(status == Status::ClosedAttachment || (status == Status::Ok && !after));

                    if (status != Status::Ok) {
                        return;
                    }
                }
            });

            CHECK(caller.close(0) == Status::Ok);
            closed.store(true, std::memory_order_release);
            calling.join();
            CHECK(polyglue_provider_release(proxy, nullptr) == Status::Ok && polyglue_provider_release(owner, nullptr) == Status::Ok);
            CHECK(provider.close(0) == Status::Ok);
        }
    }

    // A close waits for a call on a provider of the host even when the call ends while it waits.
    static void testCloseWaitsForAdmittedCalls() {
        for (int round = 0; round < 200; ++round) {
            detail::HostAttachment provider(anyThread);
            const auto owner = bind(scope(provider));
            abi::ProviderCall call{};
            CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == Status::Ok);
            std::thread leaving([&] { CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok && polyglue_provider_leave(call.pin, nullptr) == Status::Ok); });
            CHECK(provider.close(60000) == Status::Ok);
            leaving.join();
        }
    }
};

}  // namespace polyglue::test

int main() {
    using polyglue::test::CallerAttachmentTest;
    CallerAttachmentTest::testClosedCallerReachesNoProvider();
    CallerAttachmentTest::testClosedCallerDemandsNoItems();
    CallerAttachmentTest::testCloseEndsWaitingReaders();
    CallerAttachmentTest::testForeignAttachmentNeverHolds();
    CallerAttachmentTest::testNativeCodeClosesAlone();
    CallerAttachmentTest::testCloseRacesCalls();
    CallerAttachmentTest::testCloseWaitsForAdmittedCalls();
}
