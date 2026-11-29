#include <polyglue/async.h>

#include <atomic>
#include <barrier>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <semaphore>
#include <thread>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

struct Fixture {
    pg_async_invocation admitted{};
    std::atomic<unsigned> argument_destroys{0};
    std::atomic<unsigned> result_destroys{0};
    std::atomic<unsigned> provider_destroys{0};
    std::atomic<unsigned> entries{0};
};

struct Readiness {
    pg_token operation;
    std::barrier<>* gate = nullptr;
    unsigned signals = 0;
    unsigned destroys = 0;
    pg_status observed = PG_INTERNAL_ERROR;
    pg_status terminal = PG_INTERNAL_ERROR;
};

constexpr pg_abi_header table{PG_ABI_VERSION, sizeof(pg_abi_header)};
constexpr pg_contract_id contract{{19}};

void PG_CALL destroy_args(void* value) {
    ++static_cast<Fixture*>(value)->argument_destroys;
}

void PG_CALL destroy_result(void* value) {
    ++static_cast<Fixture*>(value)->result_destroys;
}

void PG_CALL destroy_provider(void* value) {
    ++static_cast<Fixture*>(value)->provider_destroys;
}

void PG_CALL notify(void* value) {
    auto& ready = *static_cast<Readiness*>(value);
    ++ready.signals;
    ready.observed = pg_async_observe(ready.operation, &ready.terminal);

    if (ready.gate != nullptr) {
        ready.gate->arrive_and_wait();
        ready.gate->arrive_and_wait();
    }
}

void PG_CALL destroy_notification(void* value) {
    ++static_cast<Readiness*>(value)->destroys;
}

void PG_CALL wake_consumer(void* value) {
    static_cast<std::binary_semaphore*>(value)->release();
}

void PG_CALL no_destroy(void*) {}

pg_status PG_CALL admit(const pg_async_invocation* invocation) {
    auto& fixture = *static_cast<Fixture*>(invocation->cookie);
    CHECK(invocation->arguments == &fixture);
    fixture.admitted = *invocation;
    ++fixture.entries;
    return PG_OK;
}

pg_token prepare(pg_token context, Fixture& fixture) {
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, &fixture, destroy_provider};
    pg_token provider{};
    CHECK(pg_provider_create(context, &descriptor, &provider) == PG_OK);
    pg_async_payload arguments{&fixture, destroy_args};
    pg_token prepared{};
    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, admit, &arguments, &prepared) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    return prepared;
}

void end_execution(Fixture& fixture) {
    CHECK(pg_async_execution_end(fixture.admitted.execution) == PG_OK);
    CHECK(pg_async_execution_release(fixture.admitted.execution) == PG_OK);
    CHECK(pg_async_completion_release(fixture.admitted.completion) == PG_OK);
}

void verify_cancel_during_materialization() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    pg_async_payload result{&fixture, destroy_result};
    CHECK(pg_async_complete(fixture.admitted.completion, contract, PG_OK, &result) == PG_OK);

    std::barrier gate(2);
    // clang-format off
    std::thread materializer([&] {
        pg_async_delivery delivery{};
        CHECK(pg_async_delivery_claim(operation, contract, &delivery) == PG_OK && delivery.data == &fixture);
        gate.arrive_and_wait();
        gate.arrive_and_wait();
        CHECK(static_cast<const Fixture*>(delivery.data)->result_destroys == 0);
        CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_CANCELLED);
        CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
    });
    // clang-format on

    gate.arrive_and_wait();
    CHECK(pg_async_cancel(operation) == PG_OK);
    pg_status terminal = 0;
    CHECK(pg_async_observe(operation, &terminal) == PG_OK && terminal == PG_CANCELLED);
    std::uint8_t cancelled = 0;
    CHECK(pg_async_execution_cancelled(fixture.admitted.execution, &cancelled) == PG_OK && cancelled == 1);
    CHECK(fixture.argument_destroys == 0 && fixture.result_destroys == 0 && fixture.provider_destroys == 0);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    gate.arrive_and_wait();
    materializer.join();

    pg_async_payload late{&fixture, destroy_result};
    CHECK(pg_async_complete(fixture.admitted.completion, contract, PG_OK, &late) == PG_CANCELLED && late.data == nullptr);
    CHECK(fixture.result_destroys == 2);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_context_release(context) == PG_DRAIN_PENDING && fixture.argument_destroys == 0);
    end_execution(fixture);
    CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_observer_release() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    Readiness ready{operation};
    pg_async_notification invalid{&ready, notify, nullptr};
    CHECK(pg_async_watch(operation, &invalid) == PG_INVALID_DESCRIPTOR && invalid.data == &ready);
    pg_async_notification notification{&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &notification) == PG_OK && notification.data == nullptr);
    pg_async_notification duplicate{&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &duplicate) == PG_INVALID_STATE && duplicate.data == &ready);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(ready.signals == 0 && ready.destroys == 1);
    std::uint8_t cancelled = 4;
    CHECK(pg_async_execution_cancelled(fixture.admitted.execution, &cancelled) == PG_OK && cancelled == 0);
    pg_async_payload dropped{&fixture, destroy_result};
    CHECK(pg_async_complete(fixture.admitted.completion, contract, PG_OK, &dropped) == PG_HOST_LOST && dropped.data == nullptr);
    CHECK(fixture.result_destroys == 1 && fixture.argument_destroys == 0);
    end_execution(fixture);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_notification_release_race() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    std::barrier gate(2);
    Readiness ready{operation, &gate};
    pg_async_notification notification{&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);

    // clang-format off
    std::thread producer([&] {
        pg_async_payload result{&fixture, destroy_result};
        CHECK(pg_async_complete(fixture.admitted.completion, contract, PG_OK, &result) == PG_OK);
    });
    // clang-format on

    gate.arrive_and_wait();
    CHECK(ready.signals == 1 && ready.observed == PG_NOT_READY);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    end_execution(fixture);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_context_release(context) == PG_DRAIN_PENDING && ready.destroys == 0);
    gate.arrive_and_wait();
    producer.join();

    CHECK(ready.signals == 1 && ready.destroys == 1);
    CHECK(fixture.result_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_notification_on_close() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    Readiness ready{operation};
    pg_async_notification notification{&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);

    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == PG_OK && ready.terminal == PG_CANCELLED);
    notification = {&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &notification) == PG_CLOSED_CONTEXT && notification.data == &ready);
    end_execution(fixture);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_notification_on_missing_completion() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    Readiness ready{operation};
    pg_async_notification notification{&ready, notify, destroy_notification};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);

    end_execution(fixture);
    CHECK(ready.signals == 1 && ready.destroys == 1 && ready.observed == PG_NOT_READY);
    pg_async_delivery delivery{};
    CHECK(pg_async_delivery_claim(operation, contract, &delivery) == PG_OK && delivery.status == PG_PROVIDER_FAILED);
    CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_OK);
    CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_delayed_completion() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto prepared = prepare(context, fixture);
    pg_token operation{};
    CHECK(pg_async_start(prepared, &operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    pg_async_delivery delivery{};
    CHECK(pg_async_delivery_claim(operation, contract, &delivery) == PG_NOT_READY);
    std::binary_semaphore wakeup(0);
    pg_async_notification notification{&wakeup, wake_consumer, no_destroy};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);

    // clang-format off
    std::thread producer([&] {
        pg_async_payload result{&fixture, destroy_result};
        CHECK(pg_async_complete(fixture.admitted.completion, contract, PG_OK, &result) == PG_OK);
        end_execution(fixture);
    });
    // clang-format on
    wakeup.acquire();
    CHECK(pg_async_delivery_claim(operation, contract, &delivery) == PG_OK && delivery.data == &fixture);
    CHECK(pg_async_delivery_commit(delivery.owner, PG_INTERNAL_ERROR) == PG_OK);
    producer.join();
    CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
    CHECK(pg_async_cancel(operation) == PG_OK);
    pg_status terminal = 0;
    CHECK(pg_async_observe(operation, &terminal) == PG_OK && terminal == PG_INTERNAL_ERROR);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING && fixture.result_destroys == 0);
    CHECK(pg_async_delivery_release(delivery.owner) == PG_OK && fixture.result_destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_close_race() {
    for (unsigned iteration = 0; iteration < 32; ++iteration) {
        Fixture fixture;
        pg_token context{};
        CHECK(pg_context_open(&context) == PG_OK);
        const auto prepared = prepare(context, fixture);
        pg_token operation{};
        pg_status started = PG_INTERNAL_ERROR;
        std::barrier gate(2);
        // clang-format off
        std::thread caller([&] {
            gate.arrive_and_wait();
            started = pg_async_start(prepared, &operation);
        });
        // clang-format on
        gate.arrive_and_wait();
        CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
        caller.join();

        if (started == PG_OK) {
            CHECK(fixture.entries == 1 && operation.ticket != 0);
            end_execution(fixture);
            CHECK(pg_async_operation_release(operation) == PG_OK);
        } else {
            CHECK(started == PG_CLOSED_CONTEXT && fixture.entries == 0 && operation.ticket == 0);
        }

        CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
        CHECK(pg_async_prepared_release(prepared) == PG_OK);
        CHECK(pg_context_release(context) == PG_OK);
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
