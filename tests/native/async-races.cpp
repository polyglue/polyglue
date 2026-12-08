#include <polyglue/async.h>
#include <polyglue/cancellation.h>

#include <atomic>
#include <barrier>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <semaphore>
#include <thread>

#include "callback-gate.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace polyglue::test {

class AsyncRacesTest {
   public:
    struct Fixture {
        abi::AsyncInvocation admitted{};
        std::atomic<unsigned> argumentDestroys{0};
        std::atomic<unsigned> resultDestroys{0};
        std::atomic<unsigned> providerDestroys{0};
        std::atomic<unsigned> entries{0};
    };

    struct Readiness {
        abi::Token operation;
        polyglue::test::CallbackGate* gate = nullptr;
        unsigned signals = 0;
        unsigned destroys = 0;
        abi::Status observed = Status::InternalError;
        abi::Status terminal = Status::InternalError;
    };

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{19}};

    static void POLYGLUE_CALL destroyArgs(void* value) {
        ++static_cast<Fixture*>(value)->argumentDestroys;
    }

    static void POLYGLUE_CALL destroyResult(void* value) {
        ++static_cast<Fixture*>(value)->resultDestroys;
    }

    static void POLYGLUE_CALL destroyProvider(void* value) {
        ++static_cast<Fixture*>(value)->providerDestroys;
    }

    static void POLYGLUE_CALL notify(void* value) {
        auto& ready = *static_cast<Readiness*>(value);
        ++ready.signals;
        ready.observed = polyglue_async_observe(ready.operation, &ready.terminal);

        if (ready.gate != nullptr) {
            ready.gate->holdCallback();
        }
    }

    static void POLYGLUE_CALL destroyNotification(void* value) {
        ++static_cast<Readiness*>(value)->destroys;
    }

    static void POLYGLUE_CALL wakeConsumer(void* value) {
        static_cast<std::binary_semaphore*>(value)->release();
    }

    static void POLYGLUE_CALL noDestroy(void*) {}

    struct Stop {
        unsigned signals = 0;
        unsigned destroys = 0;
    };

    static void POLYGLUE_CALL stopped(void* value) {
        ++static_cast<Stop*>(value)->signals;
    }

    static void POLYGLUE_CALL destroyStop(void* value) {
        ++static_cast<Stop*>(value)->destroys;
    }

    static void watchExecution(const Fixture& fixture, Stop& stop) {
        abi::Notification notification{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(fixture.admitted.execution, &notification) == Status::Ok && notification.data == nullptr);
    }

    static abi::Status POLYGLUE_CALL admit(const abi::AsyncInvocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        CHECK(invocation->arguments == &fixture);
        fixture.admitted = *invocation;
        ++fixture.entries;
        return Status::Ok;
    }

    static abi::Token prepare(abi::Token context, Fixture& fixture) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &fixture, destroyProvider};
        abi::Token provider{};
        CHECK(polyglue_provider_create(context, &descriptor, &provider) == Status::Ok);
        abi::AsyncPayload arguments{&fixture, destroyArgs};
        abi::Token prepared{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, admit, &arguments, &prepared) == Status::Ok);
        CHECK(polyglue_provider_release(provider) == Status::Ok);
        return prepared;
    }

    static void endExecution(Fixture& fixture) {
        CHECK(polyglue_async_execution_end(fixture.admitted.execution) == Status::Ok);
        CHECK(polyglue_async_execution_release(fixture.admitted.execution) == Status::Ok);
        CHECK(polyglue_async_completion_release(fixture.admitted.completion) == Status::Ok);
    }

    static void verifyCancelDuringMaterialization() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        abi::AsyncPayload result{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result) == Status::Ok);

        std::barrier gate(2);
        // clang-format off
        std::thread materializer([&] {
            abi::AsyncDelivery delivery{};
            CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == Status::Ok && delivery.data == &fixture);
            gate.arrive_and_wait();
            gate.arrive_and_wait();
            CHECK(static_cast<const Fixture*>(delivery.data)->resultDestroys == 0);
            CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok) == Status::Cancelled);
            CHECK(polyglue_async_delivery_release(delivery.owner) == Status::Ok);
        });
        // clang-format on

        gate.arrive_and_wait();
        CHECK(polyglue_async_cancel(operation) == Status::Ok);
        abi::Status terminal = Status::Ok;
        CHECK(polyglue_async_observe(operation, &terminal) == Status::Ok && terminal == Status::Cancelled);
        std::uint8_t cancelled = 0;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled) == Status::Ok && cancelled == 1);
        CHECK(fixture.argumentDestroys == 0 && fixture.resultDestroys == 0 && fixture.providerDestroys == 0);
        CHECK(polyglue_context_close(context) == Status::DrainPending);
        gate.arrive_and_wait();
        materializer.join();

        abi::AsyncPayload late{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &late) == Status::Cancelled && late.data == nullptr);
        CHECK(fixture.resultDestroys == 2);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::DrainPending && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyObserverRelease() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        Readiness ready{operation};
        abi::Notification invalid{&ready, notify, nullptr};
        CHECK(polyglue_async_watch(operation, &invalid) == Status::InvalidDescriptor && invalid.data == &ready);
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == Status::Ok && notification.data == nullptr);
        abi::Notification duplicate{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &duplicate) == Status::InvalidState && duplicate.data == &ready);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        CHECK(ready.signals == 0 && ready.destroys == 1);
        std::uint8_t cancelled = 4;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled) == Status::Ok && cancelled == 0);
        abi::AsyncPayload dropped{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &dropped) == Status::HostLost && dropped.data == nullptr);
        CHECK(fixture.resultDestroys == 1 && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(polyglue_context_close(context) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    // An implementation hears once when its caller cancels, when a cancellation token it observes is requested and when its context closes. Ending the execution drops an unrun watch.
    static void verifyExecutionWatch() {
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);

        Fixture cancelled;
        const auto prepared = prepare(context, cancelled);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        Stop stop;
        abi::Notification invalid{&stop, stopped, nullptr};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &invalid) == Status::InvalidDescriptor && invalid.data == &stop);
        watchExecution(cancelled, stop);
        abi::Notification duplicate{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &duplicate) == Status::InvalidState && duplicate.data == &stop);
        CHECK(polyglue_async_execution_watch(operation, &duplicate) == Status::WrongHandleKind);
        CHECK(stop.signals == 0 && stop.destroys == 0);
        CHECK(polyglue_async_cancel(operation) == Status::Ok);
        CHECK(stop.signals == 1 && stop.destroys == 1);
        Stop late;
        watchExecution(cancelled, late);
        CHECK(late.signals == 1 && late.destroys == 1);
        CHECK(polyglue_async_execution_end(cancelled.admitted.execution) == Status::Ok);
        abi::Notification ended{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &ended) == Status::InvalidState && ended.data == &stop);
        CHECK(polyglue_async_execution_release(cancelled.admitted.execution) == Status::Ok);
        CHECK(polyglue_async_completion_release(cancelled.admitted.completion) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);

        Fixture finished;
        const auto unwatched = prepare(context, finished);
        abi::Token completed{};
        CHECK(polyglue_async_start(unwatched, &completed) == Status::Ok);
        CHECK(polyglue_async_prepared_release(unwatched) == Status::Ok);
        Stop dropped;
        watchExecution(finished, dropped);
        endExecution(finished);
        CHECK(dropped.signals == 0 && dropped.destroys == 1);
        CHECK(polyglue_async_operation_release(completed) == Status::Ok);

        Fixture observing;
        abi::Token source{};
        abi::Token token{};
        CHECK(polyglue_cancel_source_create(context, &source) == Status::Ok);
        CHECK(polyglue_cancel_source_token(source, &token) == Status::Ok);
        const auto observed = prepare(context, observing);
        abi::Token requested{};
        CHECK(polyglue_async_start_observing(observed, token, &requested) == Status::Ok);
        CHECK(polyglue_async_prepared_release(observed) == Status::Ok);
        Stop request;
        watchExecution(observing, request);
        CHECK(polyglue_cancel_source_request(source) == Status::Ok);
        CHECK(request.signals == 1 && request.destroys == 1);
        endExecution(observing);
        CHECK(polyglue_async_operation_release(requested) == Status::Ok);
        CHECK(polyglue_cancel_token_release(token) == Status::Ok);
        CHECK(polyglue_cancel_source_release(source) == Status::Ok);

        Fixture closing;
        const auto open = prepare(context, closing);
        abi::Token running{};
        CHECK(polyglue_async_start(open, &running) == Status::Ok);
        CHECK(polyglue_async_prepared_release(open) == Status::Ok);
        Stop close;
        watchExecution(closing, close);
        CHECK(polyglue_context_close(context) == Status::DrainPending);
        CHECK(close.signals == 1 && close.destroys == 1);
        endExecution(closing);
        CHECK(polyglue_async_operation_release(running) == Status::Ok);
        CHECK(polyglue_context_close(context) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyNotificationReleaseRace() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        polyglue::test::CallbackGate gate;
        Readiness ready{operation, &gate};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == Status::Ok);

        // clang-format off
        std::thread producer([&] {
            abi::AsyncPayload result{&fixture, destroyResult};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result) == Status::Ok);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(ready.signals == 1 && ready.observed == Status::NotReady);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        endExecution(fixture);
        CHECK(polyglue_context_close(context) == Status::DrainPending);
        CHECK(polyglue_context_release(context) == Status::DrainPending && ready.destroys == 0);
        gate.allowReturn();
        producer.join();

        CHECK(ready.signals == 1 && ready.destroys == 1);
        CHECK(fixture.resultDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyNotificationOnClose() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        Readiness ready{operation};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == Status::Ok);

        CHECK(polyglue_context_close(context) == Status::DrainPending);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == Status::Ok && ready.terminal == Status::Cancelled);
        notification = {&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == Status::ClosedContext && notification.data == &ready);
        endExecution(fixture);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyNotificationOnMissingCompletion() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        Readiness ready{operation};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == Status::Ok);

        endExecution(fixture);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == Status::NotReady);
        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == Status::Ok && delivery.status == Status::ProviderFailed);
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok) == Status::Ok);
        CHECK(polyglue_async_delivery_release(delivery.owner) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        CHECK(polyglue_context_close(context) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyDelayedCompletion() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == Status::NotReady);
        std::binary_semaphore wakeup(0);
        abi::Notification notification{&wakeup, wakeConsumer, noDestroy};
        CHECK(polyglue_async_watch(operation, &notification) == Status::Ok);

        // clang-format off
        std::thread producer([&] {
            abi::AsyncPayload result{&fixture, destroyResult};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result) == Status::Ok);
            endExecution(fixture);
        });
        // clang-format on
        wakeup.acquire();
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == Status::Ok && delivery.data == &fixture);
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::InternalError) == Status::Ok);
        producer.join();
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_async_cancel(operation) == Status::Ok);
        abi::Status terminal = Status::Ok;
        CHECK(polyglue_async_observe(operation, &terminal) == Status::Ok && terminal == Status::InternalError);
        CHECK(polyglue_async_operation_release(operation) == Status::Ok);
        CHECK(polyglue_context_close(context) == Status::DrainPending && fixture.resultDestroys == 0);
        CHECK(polyglue_async_delivery_release(delivery.owner) == Status::Ok && fixture.resultDestroys == 1);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyCloseRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            Fixture fixture;
            abi::Token context{};
            CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
            const auto prepared = prepare(context, fixture);
            abi::Token operation{};
            abi::Status started = Status::InternalError;
            std::barrier gate(2);
            // clang-format off
            std::thread caller([&] {
                gate.arrive_and_wait();
                started = polyglue_async_start(prepared, &operation);
            });
            // clang-format on
            gate.arrive_and_wait();
            CHECK(polyglue_context_close(context) == Status::DrainPending);
            caller.join();

            if (started == Status::Ok) {
                CHECK(fixture.entries == 1 && operation.ticket != 0);
                endExecution(fixture);
                CHECK(polyglue_async_operation_release(operation) == Status::Ok);
            } else {
                CHECK(started == Status::ClosedContext && fixture.entries == 0 && operation.ticket == 0);
            }

            CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
            CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
            CHECK(polyglue_context_release(context) == Status::Ok);
        }
    }
};

}  // namespace polyglue::test

using polyglue::test::AsyncRacesTest;

int main() {
    AsyncRacesTest::verifyCancelDuringMaterialization();
    AsyncRacesTest::verifyObserverRelease();
    AsyncRacesTest::verifyExecutionWatch();
    AsyncRacesTest::verifyNotificationReleaseRace();
    AsyncRacesTest::verifyNotificationOnClose();
    AsyncRacesTest::verifyNotificationOnMissingCompletion();
    AsyncRacesTest::verifyDelayedCompletion();
    AsyncRacesTest::verifyCloseRace();
}
