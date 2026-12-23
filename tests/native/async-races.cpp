#include <polyglue/async.h>
#include <polyglue/cancellation.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <semaphore>
#include <thread>
#include <vector>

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
        ready.observed = polyglue_async_observe(ready.operation, &ready.terminal, nullptr);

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
        CHECK(polyglue_async_execution_watch(fixture.admitted.execution, &notification, nullptr) == Status::Ok && notification.data == nullptr);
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
        CHECK(polyglue_provider_create(context, &descriptor, &provider, nullptr) == Status::Ok);
        abi::AsyncPayload arguments{&fixture, destroyArgs, sizeof(fixture)};
        abi::Token prepared{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, admit, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(provider, nullptr) == Status::Ok);
        return prepared;
    }

    static void endExecution(Fixture& fixture) {
        CHECK(polyglue_async_execution_end(fixture.admitted.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_execution_release(fixture.admitted.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_completion_release(fixture.admitted.completion, nullptr) == Status::Ok);
    }

    static void verifyCancelDuringMaterialization() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        abi::AsyncPayload result{&fixture, destroyResult, sizeof(fixture)};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);

        std::barrier gate(2);
        // clang-format off
        std::thread materializer([&] {
            abi::AsyncDelivery delivery{};
            CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok && delivery.data == &fixture);
            gate.arrive_and_wait();
            gate.arrive_and_wait();
            CHECK(static_cast<const Fixture*>(delivery.data)->resultDestroys == 0);
            CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok, nullptr) == Status::Cancelled);
            CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
        });
        // clang-format on

        gate.arrive_and_wait();
        CHECK(polyglue_async_cancel(operation, nullptr) == Status::Ok);
        abi::Status terminal = Status::Ok;
        CHECK(polyglue_async_observe(operation, &terminal, nullptr) == Status::Ok && terminal == Status::Cancelled);
        std::uint8_t cancelled = 0;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled, nullptr) == Status::Ok && cancelled == 1);
        CHECK(fixture.argumentDestroys == 0 && fixture.resultDestroys == 0 && fixture.providerDestroys == 0);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        gate.arrive_and_wait();
        materializer.join();

        abi::AsyncPayload late{&fixture, destroyResult, sizeof(fixture)};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &late, nullptr) == Status::Cancelled && late.data == nullptr);
        CHECK(fixture.resultDestroys == 2);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::DrainPending && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void verifyObserverRelease() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        Readiness ready{operation};
        abi::Notification invalid{&ready, notify, nullptr};
        CHECK(polyglue_async_watch(operation, &invalid, nullptr) == Status::InvalidDescriptor && invalid.data == &ready);
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok && notification.data == nullptr);
        abi::Notification duplicate{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &duplicate, nullptr) == Status::InvalidState && duplicate.data == &ready);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(ready.signals == 0 && ready.destroys == 1);
        std::uint8_t cancelled = 4;
        CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled, nullptr) == Status::Ok && cancelled == 0);
        abi::AsyncPayload dropped{&fixture, destroyResult, sizeof(fixture)};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &dropped, nullptr) == Status::HostLost && dropped.data == nullptr);
        CHECK(fixture.resultDestroys == 1 && fixture.argumentDestroys == 0);
        endExecution(fixture);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    // An implementation hears once when its caller cancels, when a cancellation token it observes is requested and when its context closes. Ending the execution drops an unrun watch.
    static void verifyExecutionWatch() {
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);

        Fixture cancelled;
        const auto prepared = prepare(context, cancelled);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        Stop stop;
        abi::Notification invalid{&stop, stopped, nullptr};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &invalid, nullptr) == Status::InvalidDescriptor && invalid.data == &stop);
        watchExecution(cancelled, stop);
        abi::Notification duplicate{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &duplicate, nullptr) == Status::InvalidState && duplicate.data == &stop);
        CHECK(polyglue_async_execution_watch(operation, &duplicate, nullptr) == Status::WrongHandleKind);
        CHECK(stop.signals == 0 && stop.destroys == 0);
        CHECK(polyglue_async_cancel(operation, nullptr) == Status::Ok);
        CHECK(stop.signals == 1 && stop.destroys == 1);
        Stop late;
        watchExecution(cancelled, late);
        CHECK(late.signals == 1 && late.destroys == 1);
        CHECK(polyglue_async_execution_end(cancelled.admitted.execution, nullptr) == Status::Ok);
        abi::Notification ended{&stop, stopped, destroyStop};
        CHECK(polyglue_async_execution_watch(cancelled.admitted.execution, &ended, nullptr) == Status::InvalidState && ended.data == &stop);
        CHECK(polyglue_async_execution_release(cancelled.admitted.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_completion_release(cancelled.admitted.completion, nullptr) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);

        Fixture finished;
        const auto unwatched = prepare(context, finished);
        abi::Token completed{};
        CHECK(polyglue_async_start(unwatched, &completed, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(unwatched, nullptr) == Status::Ok);
        Stop dropped;
        watchExecution(finished, dropped);
        endExecution(finished);
        CHECK(dropped.signals == 0 && dropped.destroys == 1);
        CHECK(polyglue_async_operation_release(completed, nullptr) == Status::Ok);

        Fixture observing;
        abi::Token source{};
        abi::Token token{};
        CHECK(polyglue_cancel_source_create(context, &source, nullptr) == Status::Ok);
        CHECK(polyglue_cancel_source_token(source, &token, nullptr) == Status::Ok);
        const auto observed = prepare(context, observing);
        abi::Token requested{};
        CHECK(polyglue_async_start_observing(observed, token, &requested, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(observed, nullptr) == Status::Ok);
        Stop request;
        watchExecution(observing, request);
        CHECK(polyglue_cancel_source_request(source, nullptr) == Status::Ok);
        CHECK(request.signals == 1 && request.destroys == 1);
        endExecution(observing);
        CHECK(polyglue_async_operation_release(requested, nullptr) == Status::Ok);
        CHECK(polyglue_cancel_token_release(token, nullptr) == Status::Ok);
        CHECK(polyglue_cancel_source_release(source, nullptr) == Status::Ok);

        Fixture closing;
        const auto open = prepare(context, closing);
        abi::Token running{};
        CHECK(polyglue_async_start(open, &running, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(open, nullptr) == Status::Ok);
        Stop close;
        watchExecution(closing, close);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(close.signals == 1 && close.destroys == 1);
        endExecution(closing);
        CHECK(polyglue_async_operation_release(running, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    // The implementation still hears a stop after its consumer released the operation or took the result, because its execution still runs.
    static void verifyExecutionWatchAfterTheConsumerLeft() {
        for (const auto delivered : {false, true}) {
            for (const auto closing : {false, true}) {
                Fixture fixture;
                Stop stop;
                abi::Token context{};
                abi::Token source{};
                abi::Token token{};
                abi::Token operation{};
                CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
                CHECK(polyglue_cancel_source_create(context, &source, nullptr) == Status::Ok);
                CHECK(polyglue_cancel_source_token(source, &token, nullptr) == Status::Ok);
                const auto prepared = prepare(context, fixture);
                CHECK(polyglue_async_start_observing(prepared, token, &operation, nullptr) == Status::Ok);
                CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
                watchExecution(fixture, stop);

                if (delivered) {
                    abi::AsyncPayload result{&fixture, destroyResult, sizeof(fixture)};
                    abi::AsyncDelivery delivery{};
                    CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
                    CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok);
                    CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok, nullptr) == Status::Ok);
                    CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
                }

                CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok && stop.signals == 0);
                CHECK(closing ? polyglue_context_close(context, nullptr) == Status::DrainPending : polyglue_cancel_source_request(source, nullptr) == Status::Ok);
                CHECK(stop.signals == 1 && stop.destroys == 1);

                endExecution(fixture);
                CHECK(polyglue_cancel_token_release(token, nullptr) == Status::Ok);
                CHECK(polyglue_cancel_source_release(source, nullptr) == Status::Ok);
                CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
                CHECK(polyglue_context_release(context, nullptr) == Status::Ok && stop.signals == 1);
            }
        }
    }

    static void POLYGLUE_CALL endWhenReady(void* value) {
        endExecution(*static_cast<Fixture*>(value));
    }

    // The readiness of a stopped operation runs first and may end the execution, which drops the watch unrun.
    static void verifyWatchNeverStartsAfterTheEnd() {
        for (unsigned stopKind = 0; stopKind < 3; ++stopKind) {
            Fixture fixture;
            Stop stop;
            abi::Token context{};
            abi::Token source{};
            abi::Token token{};
            abi::Token operation{};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            CHECK(polyglue_cancel_source_create(context, &source, nullptr) == Status::Ok);
            CHECK(polyglue_cancel_source_token(source, &token, nullptr) == Status::Ok);
            const auto prepared = prepare(context, fixture);
            CHECK(polyglue_async_start_observing(prepared, token, &operation, nullptr) == Status::Ok);
            CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
            abi::Notification ready{&fixture, endWhenReady, noDestroy};
            CHECK(polyglue_async_watch(operation, &ready, nullptr) == Status::Ok);
            watchExecution(fixture, stop);

            if (stopKind == 0) {
                CHECK(polyglue_async_cancel(operation, nullptr) == Status::Ok);
            } else if (stopKind == 1) {
                CHECK(polyglue_cancel_source_request(source, nullptr) == Status::Ok);
            } else {
                CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
            }

            CHECK(stop.signals == 0 && stop.destroys == 1);
            CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
            CHECK(polyglue_cancel_token_release(token, nullptr) == Status::Ok);
            CHECK(polyglue_cancel_source_release(source, nullptr) == Status::Ok);
            CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }

    static void POLYGLUE_CALL holdStop(void* value) {
        static_cast<polyglue::test::CallbackGate*>(value)->holdCallback();
    }

    // An end on another thread while the watch runs returns at once, and the arguments and the provider stay until the watch returned.
    static void verifyEndDuringTheWatch() {
        Fixture fixture;
        abi::Token context{};
        abi::Token operation{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        polyglue::test::CallbackGate gate;
        abi::Notification notification{&gate, holdStop, noDestroy};
        CHECK(polyglue_async_execution_watch(fixture.admitted.execution, &notification, nullptr) == Status::Ok);

        // clang-format off
        std::thread canceller([&] {
            CHECK(polyglue_async_cancel(operation, nullptr) == Status::Ok);
        });
        // clang-format on

        gate.waitUntilEntered();
        endExecution(fixture);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(fixture.argumentDestroys == 0 && fixture.providerDestroys == 0);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        gate.allowReturn();
        canceller.join();
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void verifyNotificationReleaseRace() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        polyglue::test::CallbackGate gate;
        Readiness ready{operation, &gate};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok);

        // clang-format off
        std::thread producer([&] {
            abi::AsyncPayload result{&fixture, destroyResult, sizeof(fixture)};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(ready.signals == 1 && ready.observed == Status::NotReady);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        endExecution(fixture);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_context_release(context, nullptr) == Status::DrainPending && ready.destroys == 0);
        gate.allowReturn();
        producer.join();

        CHECK(ready.signals == 1 && ready.destroys == 1);
        CHECK(fixture.resultDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void verifyNotificationOnClose() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        Readiness ready{operation};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok);

        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == Status::Ok && ready.terminal == Status::Cancelled);
        notification = {&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::ClosedContext && notification.data == &ready);
        endExecution(fixture);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void verifyNotificationOnMissingCompletion() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        Readiness ready{operation};
        abi::Notification notification{&ready, notify, destroyNotification};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok);

        endExecution(fixture);
        CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == Status::NotReady);
        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok && delivery.status == Status::ProviderFailed);
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok, nullptr) == Status::Ok);
        CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void verifyDelayedCompletion() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto prepared = prepare(context, fixture);
        abi::Token operation{};
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::NotReady);
        std::binary_semaphore wakeup(0);
        abi::Notification notification{&wakeup, wakeConsumer, noDestroy};
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok);

        // clang-format off
        std::thread producer([&] {
            abi::AsyncPayload result{&fixture, destroyResult, sizeof(fixture)};
            CHECK(polyglue_async_complete(fixture.admitted.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
            endExecution(fixture);
        });
        // clang-format on
        wakeup.acquire();
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok && delivery.data == &fixture);
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::InternalError, nullptr) == Status::Ok);
        producer.join();
        CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
        CHECK(polyglue_async_cancel(operation, nullptr) == Status::Ok);
        abi::Status terminal = Status::Ok;
        CHECK(polyglue_async_observe(operation, &terminal, nullptr) == Status::Ok && terminal == Status::InternalError);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending && fixture.resultDestroys == 0);
        CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok && fixture.resultDestroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    // Threads that start one prepared operation together enter the provider once, and every other start learns that the right is used.
    static void verifyStartRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            Fixture fixture;
            abi::Token context{};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            const auto prepared = prepare(context, fixture);
            std::array<abi::Token, 4> operations{};
            std::array<abi::Status, 4> outcomes{};
            std::barrier gate(static_cast<std::ptrdiff_t>(outcomes.size()));
            std::vector<std::thread> callers;

            for (std::size_t index = 0; index < outcomes.size(); ++index) {
                // clang-format off
                callers.emplace_back([&, index] {
                    gate.arrive_and_wait();
                    outcomes[index] = polyglue_async_start(prepared, &operations[index], nullptr);
                });
                // clang-format on
            }

            for (auto& caller : callers) {
                caller.join();
            }

            CHECK(std::count(outcomes.begin(), outcomes.end(), Status::Ok) == 1 && std::count(outcomes.begin(), outcomes.end(), Status::InvalidState) == 3);
            CHECK(fixture.entries == 1);
            endExecution(fixture);

            for (std::size_t index = 0; index < outcomes.size(); ++index) {
                CHECK((outcomes[index] == Status::Ok) == (operations[index].ticket != 0));
                CHECK(outcomes[index] != Status::Ok || polyglue_async_operation_release(operations[index], nullptr) == Status::Ok);
            }

            CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
            CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
            CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }

    static void verifyCloseRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            Fixture fixture;
            abi::Token context{};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            const auto prepared = prepare(context, fixture);
            abi::Token operation{};
            abi::Status started = Status::InternalError;
            std::barrier gate(2);
            // clang-format off
            std::thread caller([&] {
                gate.arrive_and_wait();
                started = polyglue_async_start(prepared, &operation, nullptr);
            });
            // clang-format on
            gate.arrive_and_wait();
            CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
            caller.join();

            if (started == Status::Ok) {
                CHECK(fixture.entries == 1 && operation.ticket != 0);
                endExecution(fixture);
                CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
            } else {
                CHECK(started == Status::ClosedContext && fixture.entries == 0 && operation.ticket == 0);
            }

            CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
            CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }
};

}  // namespace polyglue::test

using polyglue::test::AsyncRacesTest;

int main() {
    AsyncRacesTest::verifyCancelDuringMaterialization();
    AsyncRacesTest::verifyObserverRelease();
    AsyncRacesTest::verifyExecutionWatch();
    AsyncRacesTest::verifyExecutionWatchAfterTheConsumerLeft();
    AsyncRacesTest::verifyWatchNeverStartsAfterTheEnd();
    AsyncRacesTest::verifyEndDuringTheWatch();
    AsyncRacesTest::verifyNotificationReleaseRace();
    AsyncRacesTest::verifyNotificationOnClose();
    AsyncRacesTest::verifyNotificationOnMissingCompletion();
    AsyncRacesTest::verifyDelayedCompletion();
    AsyncRacesTest::verifyStartRace();
    AsyncRacesTest::verifyCloseRace();
}
