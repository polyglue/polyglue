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
        polyglue_async_invocation admitted{};
        std::atomic<unsigned> argumentDestroys{0};
        std::atomic<unsigned> resultDestroys{0};
        std::atomic<unsigned> providerDestroys{0};
        std::atomic<unsigned> entries{0};
    };

    struct Readiness {
        polyglue_token operation;
        polyglue::test::CallbackGate* gate = nullptr;
        unsigned signals = 0;
        unsigned destroys = 0;
        polyglue_status observed = POLYGLUE_INTERNAL_ERROR;
        polyglue_status terminal = POLYGLUE_INTERNAL_ERROR;
    };

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    static constexpr polyglue_contract_id contract{{19}};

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
        polyglue_notification notification{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(fixture.admitted.execution, &notification) == POLYGLUE_OK && notification.data == nullptr);
    }

    static polyglue_status POLYGLUE_CALL admit(const polyglue_async_invocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        CHECK(invocation->arguments == &fixture);
        fixture.admitted = *invocation;
        ++fixture.entries;
        return POLYGLUE_OK;
    }

    static polyglue_token prepare(polyglue_token context, Fixture& fixture) {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &fixture, destroyProvider};
        polyglue_token provider{};
        CHECK(polyglue_provider_create(context, &descriptor, &provider) == POLYGLUE_OK);
        polyglue_async_payload arguments{&fixture, destroyArgs};
        polyglue_token prepared{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, admit, &arguments, &prepared) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
        return prepared;
    }

    static void endExecution(Fixture& fixture) {
        CHECK(polyglue_async_execution_end(fixture.admitted.execution) == POLYGLUE_OK);
        CHECK(polyglue_async_execution_release(fixture.admitted.execution) == POLYGLUE_OK);
        CHECK(polyglue_async_completion_release(fixture.admitted.completion) == POLYGLUE_OK);
    }

    static void verifyCancelDuringMaterialization() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        polyglue_async_payload result{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);

        std::barrier gate(2);
        // clang-format off
        std::thread materializer([&] {
            polyglue_async_delivery delivery{};
            CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.data == &fixture);
            gate.arrive_and_wait();
            gate.arrive_and_wait();
            CHECK(static_cast<const Fixture*>(delivery.data)->resultDestroys == 0);
            CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK) == POLYGLUE_CANCELLED);
            CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
        });
        // clang-format on

        gate.arrive_and_wait();
        CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
        polyglue_status terminal = 0;
        CHECK(polyglue_async_observe(operation, &terminal) == POLYGLUE_OK && terminal == POLYGLUE_CANCELLED);
        std::uint8_t cancelled = 0;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled) == POLYGLUE_OK && cancelled == 1);
        CHECK(fixture.argumentDestroys == 0 && fixture.resultDestroys == 0 && fixture.providerDestroys == 0);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        gate.arrive_and_wait();
        materializer.join();

        polyglue_async_payload late{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &late) == POLYGLUE_CANCELLED && late.data == nullptr);
        CHECK(fixture.resultDestroys == 2);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyObserverRelease() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        Readiness ready{operation};
        polyglue_notification invalid{&ready, notify, nullptr};
        CHECK(polyglue_async_watch(operation, &invalid) == POLYGLUE_INVALID_DESCRIPTOR && invalid.data == &ready);
        polyglue_notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK && notification.data == nullptr);
        polyglue_notification duplicate{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &duplicate) == POLYGLUE_INVALID_STATE && duplicate.data == &ready);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(ready.signals == 0 && ready.destroys == 1);
        std::uint8_t cancelled = 4;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled) == POLYGLUE_OK && cancelled == 0);
        polyglue_async_payload dropped{&fixture, destroyResult};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &dropped) == POLYGLUE_HOST_LOST && dropped.data == nullptr);
        CHECK(fixture.resultDestroys == 1 && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    // An implementation hears once when its caller cancels, when a cancellation token it observes is requested and when its context closes. Ending the execution drops an unrun watch.
    static void verifyExecutionWatch() {
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);

        Fixture cancelled;
        const auto prepared = prepare(context, cancelled);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        Stop stop;
        polyglue_notification invalid{&stop, stopped, nullptr};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &invalid) == POLYGLUE_INVALID_DESCRIPTOR && invalid.data == &stop);
        watchExecution(cancelled, stop);
        polyglue_notification duplicate{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &duplicate) == POLYGLUE_INVALID_STATE && duplicate.data == &stop);
        CHECK(polyglue_async_execution_watch(operation, &duplicate) == POLYGLUE_WRONG_HANDLE_KIND);
        CHECK(stop.signals == 0 && stop.destroys == 0);
        CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
        CHECK(stop.signals == 1 && stop.destroys == 1);
        Stop late;
        watchExecution(cancelled, late);
        CHECK(late.signals == 1 && late.destroys == 1);
        CHECK(polyglue_async_execution_end(cancelled.admitted.execution) == POLYGLUE_OK);
        polyglue_notification ended{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &ended) == POLYGLUE_INVALID_STATE && ended.data == &stop);
        CHECK(polyglue_async_execution_release(cancelled.admitted.execution) == POLYGLUE_OK);
        CHECK(polyglue_async_completion_release(cancelled.admitted.completion) == POLYGLUE_OK);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

        Fixture finished;
        const auto unwatched = prepare(context, finished);
        polyglue_token completed{};
        CHECK(polyglue_async_start(unwatched, &completed) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(unwatched) == POLYGLUE_OK);
        Stop dropped;
        watchExecution(finished, dropped);
        endExecution(finished);
        CHECK(dropped.signals == 0 && dropped.destroys == 1);
        CHECK(polyglue_async_operation_release(completed) == POLYGLUE_OK);

        Fixture observing;
        polyglue_token source{};
        polyglue_token token{};
        CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
        const auto observed = prepare(context, observing);
        polyglue_token requested{};
        CHECK(polyglue_async_start_observing(observed, token, &requested) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(observed) == POLYGLUE_OK);
        Stop request;
        watchExecution(observing, request);
        CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
        CHECK(request.signals == 1 && request.destroys == 1);
        endExecution(observing);
        CHECK(polyglue_async_operation_release(requested) == POLYGLUE_OK);
        CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);

        Fixture closing;
        const auto open = prepare(context, closing);
        polyglue_token running{};
        CHECK(polyglue_async_start(open, &running) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(open) == POLYGLUE_OK);
        Stop close;
        watchExecution(closing, close);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        CHECK(close.signals == 1 && close.destroys == 1);
        endExecution(closing);
        CHECK(polyglue_async_operation_release(running) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyNotificationReleaseRace() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        polyglue::test::CallbackGate gate;
        Readiness ready{operation, &gate};
        polyglue_notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

        // clang-format off
        std::thread producer([&] {
            polyglue_async_payload result{&fixture, destroyResult};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(ready.signals == 1 && ready.observed == POLYGLUE_NOT_READY);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        endExecution(fixture);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING && ready.destroys == 0);
        gate.allowReturn();
        producer.join();

        CHECK(ready.signals == 1 && ready.destroys == 1);
        CHECK(fixture.resultDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyNotificationOnClose() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        Readiness ready{operation};
        polyglue_notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == POLYGLUE_OK && ready.terminal == POLYGLUE_CANCELLED);
        notification = {&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_CLOSED_CONTEXT && notification.data == &ready);
        endExecution(fixture);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyNotificationOnMissingCompletion() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        Readiness ready{operation};
        polyglue_notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

        endExecution(fixture);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == POLYGLUE_NOT_READY);
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.status == POLYGLUE_PROVIDER_FAILED);
        CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK) == POLYGLUE_OK);
        CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyDelayedCompletion() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto prepared = prepare(context, fixture);
        polyglue_token operation{};
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_NOT_READY);
        std::binary_semaphore wakeup(0);
        polyglue_notification notification{&wakeup, wakeConsumer, noDestroy};
        CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

        // clang-format off
        std::thread producer([&] {
            polyglue_async_payload result{&fixture, destroyResult};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
            endExecution(fixture);
        });
        // clang-format on
        wakeup.acquire();
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.data == &fixture);
        CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_INTERNAL_ERROR) == POLYGLUE_OK);
        producer.join();
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
        polyglue_status terminal = 0;
        CHECK(polyglue_async_observe(operation, &terminal) == POLYGLUE_OK && terminal == POLYGLUE_INTERNAL_ERROR);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING && fixture.resultDestroys == 0);
        CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK && fixture.resultDestroys == 1);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyCloseRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            Fixture fixture;
            polyglue_token context{};
            CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
            const auto prepared = prepare(context, fixture);
            polyglue_token operation{};
            polyglue_status started = POLYGLUE_INTERNAL_ERROR;
            std::barrier gate(2);
            // clang-format off
            std::thread caller([&] {
                gate.arrive_and_wait();
                started = polyglue_async_start(prepared, &operation);
            });
            // clang-format on
            gate.arrive_and_wait();
            CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
            caller.join();

            if (started == POLYGLUE_OK) {
                CHECK(fixture.entries == 1 && operation.ticket != 0);
                endExecution(fixture);
                CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
            } else {
                CHECK(started == POLYGLUE_CLOSED_CONTEXT && fixture.entries == 0 && operation.ticket == 0);
            }

            CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
            CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
            CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
