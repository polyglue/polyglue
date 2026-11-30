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
    polyglue_async_invocation invocation{};
    unsigned entries = 0;
    unsigned destroys = 0;
    unsigned signals = 0;
};

constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
constexpr polyglue_contract_id contract{{21}};

void POLYGLUE_CALL noop(void*) {}

void POLYGLUE_CALL destroy(void* pointer) {
    ++static_cast<Fixture*>(pointer)->destroys;
}

void POLYGLUE_CALL notify(void* pointer) {
    ++static_cast<Fixture*>(pointer)->signals;
}

polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* invocation) {
    auto& fixture = *static_cast<Fixture*>(invocation->cookie);
    fixture.invocation = *invocation;
    ++fixture.entries;
    return POLYGLUE_OK;
}

polyglue_token bind(polyglue_token context, Fixture& fixture) {
    polyglue_token provider{};
    const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &fixture, noop};
    CHECK(polyglue_provider_create(context, &descriptor, &provider) == POLYGLUE_OK);
    return provider;
}

void test_rejected_capture_and_start() {
    Fixture fixture;
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const auto provider = bind(context, fixture);
    polyglue_async_payload arguments{&fixture, destroy};
    polyglue_token prepared{};

    allocations_before_failure = 0;
    const auto captured = polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared);
    allocations_before_failure = -1;
    CHECK(captured == POLYGLUE_RESOURCE_EXHAUSTED && arguments.data == &fixture && prepared.ticket == 0);
    CHECK(fixture.destroys == 0);

    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
    polyglue_token operation{};

    allocations_before_failure = 1;
    const auto started = polyglue_async_start(prepared, &operation);
    allocations_before_failure = -1;
    CHECK(started == POLYGLUE_RESOURCE_EXHAUSTED && operation.ticket == 0 && fixture.entries == 0);
    CHECK(fixture.destroys == 1);
    CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void test_no_allocations_after_admission() {
    Fixture fixture;
    polyglue_token context{};
    polyglue_token source{};
    polyglue_token token{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
    const auto provider = bind(context, fixture);
    polyglue_async_payload arguments{&fixture, destroy};
    polyglue_token prepared{};
    polyglue_token operation{};
    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == POLYGLUE_OK);
    CHECK(polyglue_async_start_observing(prepared, token, &operation) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
    polyglue_async_payload result{&fixture, destroy};
    polyglue_async_delivery delivery{};
    polyglue_notification notification{&fixture, notify, destroy};

    allocations_before_failure = 0;
    CHECK(polyglue_async_watch(operation, &notification) == POLYGLUE_OK);
    CHECK(polyglue_async_complete(fixture.invocation.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
    CHECK(polyglue_async_delivery_claim(operation, contract, &delivery) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
    CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(fixture.invocation.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(fixture.invocation.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(fixture.invocation.completion) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
    CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    allocations_before_failure = -1;
    CHECK(fixture.destroys == 3 && fixture.signals == 1);
}

void test_observer_allocation_rollback() {
    Fixture fixture;
    polyglue_token context{};
    polyglue_token source{};
    polyglue_token token{};
    polyglue_token observer{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
    polyglue_notification notification{&fixture, notify, destroy};

    allocations_before_failure = 2;
    const auto subscribed = polyglue_cancel_token_subscribe(token, &notification, &observer);
    allocations_before_failure = -1;
    CHECK(subscribed == POLYGLUE_RESOURCE_EXHAUSTED && notification.data == &fixture && observer.ticket == 0);
    CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
    CHECK(fixture.signals == 0 && fixture.destroys == 0);
    CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void test_value_allocation_rollback() {
    const std::uint8_t input[] = {0, 255};

    for (int remaining = 0; remaining < 3; ++remaining) {
        polyglue_token context{};
        polyglue_token owner{};
        CHECK(polyglue_context_open(&context) == POLYGLUE_OK);

        allocations_before_failure = remaining;
        const auto copied = polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input, sizeof(input)}, &owner);
        allocations_before_failure = -1;

        CHECK(copied == POLYGLUE_RESOURCE_EXHAUSTED && owner.ticket == 0);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input, sizeof(input)}, &owner) == POLYGLUE_OK);

    allocations_before_failure = 0;
    CHECK(polyglue_value_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
