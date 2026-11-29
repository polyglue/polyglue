#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

thread_local int allocations_before_failure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

struct Fixture {
    pg_async_invocation invocation{};
    unsigned entries = 0;
    unsigned destroys = 0;
    unsigned signals = 0;
};

constexpr pg_abi_header table{PG_ABI_VERSION, sizeof(pg_abi_header)};
constexpr pg_contract_id contract{{21}};

void PG_CALL noop(void*) {}

void PG_CALL destroy(void* pointer) {
    ++static_cast<Fixture*>(pointer)->destroys;
}

void PG_CALL notify(void* pointer) {
    ++static_cast<Fixture*>(pointer)->signals;
}

pg_status PG_CALL enter(const pg_async_invocation* invocation) {
    auto& fixture = *static_cast<Fixture*>(invocation->cookie);
    fixture.invocation = *invocation;
    ++fixture.entries;
    return PG_OK;
}

pg_token bind(pg_token context, Fixture& fixture) {
    pg_token provider{};
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, &fixture, noop};
    CHECK(pg_provider_create(context, &descriptor, &provider) == PG_OK);
    return provider;
}

void test_rejected_capture_and_start() {
    Fixture fixture;
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    const auto provider = bind(context, fixture);
    pg_async_payload arguments{&fixture, destroy};
    pg_token prepared{};

    allocations_before_failure = 0;
    const auto captured = pg_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared);
    allocations_before_failure = -1;
    CHECK(captured == PG_RESOURCE_EXHAUSTED && arguments.data == &fixture && prepared.ticket == 0);
    CHECK(fixture.destroys == 0);

    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    pg_token operation{};

    allocations_before_failure = 1;
    const auto started = pg_async_start(prepared, &operation);
    allocations_before_failure = -1;
    CHECK(started == PG_RESOURCE_EXHAUSTED && operation.ticket == 0 && fixture.entries == 0);
    CHECK(fixture.destroys == 1);
    CHECK(pg_async_start(prepared, &operation) == PG_INVALID_STATE);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void test_no_allocations_after_admission() {
    Fixture fixture;
    pg_token context{};
    pg_token source{};
    pg_token token{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    const auto provider = bind(context, fixture);
    pg_async_payload arguments{&fixture, destroy};
    pg_token prepared{};
    pg_token operation{};
    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == PG_OK);
    CHECK(pg_async_start_observing(prepared, token, &operation) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    pg_async_payload result{&fixture, destroy};
    pg_async_delivery delivery{};
    pg_notification notification{&fixture, notify, destroy};

    allocations_before_failure = 0;
    CHECK(pg_async_watch(operation, &notification) == PG_OK);
    CHECK(pg_async_complete(fixture.invocation.completion, contract, PG_OK, &result) == PG_OK);
    CHECK(pg_async_delivery_claim(operation, contract, &delivery) == PG_OK);
    CHECK(pg_cancel_source_request(source) == PG_OK);
    CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
    CHECK(pg_async_execution_end(fixture.invocation.execution) == PG_OK);
    CHECK(pg_async_execution_release(fixture.invocation.execution) == PG_OK);
    CHECK(pg_async_completion_release(fixture.invocation.completion) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    allocations_before_failure = -1;
    CHECK(fixture.destroys == 3 && fixture.signals == 1);
}

void test_observer_allocation_rollback() {
    Fixture fixture;
    pg_token context{};
    pg_token source{};
    pg_token token{};
    pg_token observer{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    pg_notification notification{&fixture, notify, destroy};

    allocations_before_failure = 2;
    const auto subscribed = pg_cancel_token_subscribe(token, &notification, &observer);
    allocations_before_failure = -1;
    CHECK(subscribed == PG_RESOURCE_EXHAUSTED && notification.data == &fixture && observer.ticket == 0);
    CHECK(pg_cancel_source_request(source) == PG_OK);
    CHECK(fixture.signals == 0 && fixture.destroys == 0);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void test_value_allocation_rollback() {
    const std::uint8_t input[] = {0, 255};

    for (int remaining = 0; remaining < 3; ++remaining) {
        pg_token context{};
        pg_token owner{};
        CHECK(pg_context_open(&context) == PG_OK);

        allocations_before_failure = remaining;
        const auto copied = pg_value_copy(context, PG_VALUE_BYTES, {input, sizeof(input)}, &owner);
        allocations_before_failure = -1;

        CHECK(copied == PG_RESOURCE_EXHAUSTED && owner.ticket == 0);
        CHECK(pg_context_close(context) == PG_OK);
        CHECK(pg_context_release(context) == PG_OK);
    }

    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_value_copy(context, PG_VALUE_BYTES, {input, sizeof(input)}, &owner) == PG_OK);

    allocations_before_failure = 0;
    CHECK(pg_value_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    allocations_before_failure = -1;
}

}  // namespace

void* operator new(std::size_t size) {
    if (allocations_before_failure == 0) {
        throw std::bad_alloc();
    }

    if (allocations_before_failure > 0) {
        --allocations_before_failure;
    }

    auto* memory = std::malloc(size == 0 ? 1 : size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

int main() {
    test_rejected_capture_and_start();
    test_no_allocations_after_admission();
    test_observer_allocation_rollback();
    test_value_allocation_rollback();
}
