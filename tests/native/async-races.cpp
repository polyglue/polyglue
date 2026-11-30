#include <polyglue/async.h>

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

namespace {

struct Fixture {
    polyglue_async_invocation admitted{};
    std::atomic<unsigned> argument_destroys{0};
    std::atomic<unsigned> result_destroys{0};
    std::atomic<unsigned> provider_destroys{0};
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

constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
constexpr polyglue_contract_id contract{{19}};

void POLYGLUE_CALL destroy_args(void* value) {
    ++static_cast<Fixture*>(value)->argument_destroys;
}

void POLYGLUE_CALL destroy_result(void* value) {
    ++static_cast<Fixture*>(value)->result_destroys;
}

void POLYGLUE_CALL destroy_provider(void* value) {
    ++static_cast<Fixture*>(value)->provider_destroys;
}

void POLYGLUE_CALL notify(void* value) {
    auto& ready = *static_cast<Readiness*>(value);
    ++ready.signals;
    ready.observed = polyglue_async_observe(ready.operation, &ready.terminal);

    if (ready.gate != nullptr) {
        ready.gate->hold_callback();
    }
}

void POLYGLUE_CALL destroy_notification(void* value) {
    ++static_cast<Readiness*>(value)->destroys;
}

void POLYGLUE_CALL wake_consumer(void* value) {
    static_cast<std::binary_semaphore*>(value)->release();
}

void POLYGLUE_CALL no_destroy(void*) {}

polyglue_status POLYGLUE_CALL admit(const polyglue_async_invocation* invocation) {
    auto& fixture = *static_cast<Fixture*>(invocation->cookie);
    CHECK(invocation->arguments == &fixture);
    fixture.admitted = *invocation;
    ++fixture.entries;
    return POLYGLUE_OK;
}

polyglue_token prepare(polyglue_token context, Fixture& fixture) {
    const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &fixture, destroy_provider};
    polyglue_token provider{};
    CHECK(polyglue_provider_create(context, &descriptor, &provider) == POLYGLUE_OK);
    polyglue_async_payload arguments{&fixture, destroy_args};
    polyglue_token prepared{};
    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, admit, &arguments, &prepared) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
    return prepared;
}

void end_execution(Fixture& fixture) {
    CHECK(polyglue_async_execution_end(fixture.admitted.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(fixture.admitted.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(fixture.admitted.completion) == POLYGLUE_OK);
}

void verify_cancel_during_materialization() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    polyglue_async_payload result{&fixture, destroy_result};
    CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);

    std::barrier gate(2);
    // clang-format off
    std::thread materializer([&] {
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.data == &fixture);
        gate.arrive_and_wait();
        gate.arrive_and_wait();
        CHECK(static_cast<const Fixture*>(delivery.data)->result_destroys == 0);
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
    CHECK(fixture.argument_destroys == 0 && fixture.result_destroys == 0 && fixture.provider_destroys == 0);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    gate.arrive_and_wait();
    materializer.join();

    polyglue_async_payload late{&fixture, destroy_result};
    CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &late) == POLYGLUE_CANCELLED && late.data == nullptr);
    CHECK(fixture.result_destroys == 2);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING && fixture.argument_destroys == 0);
    end_execution(fixture);
    CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_observer_release() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    Readiness ready{operation};
    polyglue_notification invalid{&ready, notify, nullptr};
    CHECK(polyglue_async_watch(operation, &invalid) == POLYGLUE_INVALID_DESCRIPTOR && invalid.data == &ready);
    polyglue_notification notification{&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK && notification.data == nullptr);
    polyglue_notification duplicate{&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &duplicate) == POLYGLUE_INVALID_STATE && duplicate.data == &ready);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(ready.signals == 0 && ready.destroys == 1);
    std::uint8_t cancelled = 4;
    CHECK(polyglue_async_execution_cancelled(fixture.admitted.execution, &cancelled) == POLYGLUE_OK && cancelled == 0);
    polyglue_async_payload dropped{&fixture, destroy_result};
    CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &dropped) == POLYGLUE_HOST_LOST && dropped.data == nullptr);
    CHECK(fixture.result_destroys == 1 && fixture.argument_destroys == 0);
    end_execution(fixture);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_notification_release_race() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    polyglue::test::CallbackGate gate;
    Readiness ready{operation, &gate};
    polyglue_notification notification{&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

    // clang-format off
    std::thread producer([&] {
        polyglue_async_payload result{&fixture, destroy_result};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
    });
    // clang-format on

    gate.wait_until_entered();
    CHECK(ready.signals == 1 && ready.observed == POLYGLUE_NOT_READY);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    end_execution(fixture);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING && ready.destroys == 0);
    gate.allow_return();
    producer.join();

    CHECK(ready.signals == 1 && ready.destroys == 1);
    CHECK(fixture.result_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_notification_on_close() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    Readiness ready{operation};
    polyglue_notification notification{&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == POLYGLUE_OK && ready.terminal == POLYGLUE_CANCELLED);
    notification = {&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_CLOSED_CONTEXT && notification.data == &ready);
    end_execution(fixture);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_notification_on_missing_completion() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    Readiness ready{operation};
    polyglue_notification notification{&ready, notify, destroy_notification};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

    end_execution(fixture);
    CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == POLYGLUE_NOT_READY);
    polyglue_async_delivery delivery{};
    CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.status == POLYGLUE_PROVIDER_FAILED);
    CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK) == POLYGLUE_OK);
    CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_delayed_completion() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto prepared = prepare(context, fixture);
    polyglue_token operation{};
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    polyglue_async_delivery delivery{};
    CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_NOT_READY);
    std::binary_semaphore wakeup(0);
    polyglue_notification notification{&wakeup, wake_consumer, no_destroy};
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);

    // clang-format off
    std::thread producer([&] {
        polyglue_async_payload result{&fixture, destroy_result};
        CHECK(polyglue_async_complete(fixture.admitted.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
        end_execution(fixture);
    });
    // clang-format on
    wakeup.acquire();
    CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK && delivery.data == &fixture);
    CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_INTERNAL_ERROR) == POLYGLUE_OK);
    producer.join();
    CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
    polyglue_status terminal = 0;
    CHECK(polyglue_async_observe(operation, &terminal) == POLYGLUE_OK && terminal == POLYGLUE_INTERNAL_ERROR);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING && fixture.result_destroys == 0);
    CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK && fixture.result_destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void verify_close_race() {
    for (unsigned iteration = 0; iteration < 32; ++iteration) {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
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
            end_execution(fixture);
            CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        } else {
            CHECK(started == POLYGLUE_CLOSED_CONTEXT && fixture.entries == 0 && operation.ticket == 0);
        }

        CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }
}

}  // namespace

int main() {
    verify_cancel_during_materialization();
    verify_observer_release();
    verify_notification_release_race();
    verify_notification_on_close();
    verify_notification_on_missing_completion();
    verify_delayed_completion();
    verify_close_race();
}
