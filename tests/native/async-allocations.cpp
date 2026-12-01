#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace polyglue::test {

class AsyncAllocationsTest {
   public:
    static inline thread_local int allocationsBeforeFailure = -1;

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

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    static constexpr polyglue_contract_id contract{{21}};

    static void POLYGLUE_CALL noop(void*) {}

    static void POLYGLUE_CALL destroy(void* pointer) {
        ++static_cast<Fixture*>(pointer)->destroys;
    }

    static void POLYGLUE_CALL notify(void* pointer) {
        ++static_cast<Fixture*>(pointer)->signals;
    }

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        fixture.invocation = *invocation;
        ++fixture.entries;
        return POLYGLUE_OK;
    }

    static polyglue_token bind(polyglue_token context, Fixture& fixture) {
        polyglue_token provider{};
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &fixture, noop};
        CHECK(polyglue_provider_create(context, &descriptor, &provider) == POLYGLUE_OK);
        return provider;
    }

    static void testRejectedCaptureAndStart() {
        Fixture fixture;
        polyglue_token context{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        const auto provider = bind(context, fixture);
        polyglue_async_payload arguments{&fixture, destroy};
        polyglue_token prepared{};

        allocationsBeforeFailure = 0;
        const auto captured = polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared);
        allocationsBeforeFailure = -1;
        CHECK(captured == POLYGLUE_RESOURCE_EXHAUSTED && arguments.data == &fixture && prepared.ticket == 0);
        CHECK(fixture.destroys == 0);

        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
        polyglue_token operation{};

        allocationsBeforeFailure = 1;
        const auto started = polyglue_async_start(prepared, &operation);
        allocationsBeforeFailure = -1;
        CHECK(started == POLYGLUE_RESOURCE_EXHAUSTED && operation.ticket == 0 && fixture.entries == 0);
        CHECK(fixture.destroys == 1);
        CHECK(polyglue_async_start(prepared, &operation) == POLYGLUE_INVALID_STATE);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void testNoAllocationsAfterAdmission() {
        Fixture fixture;
        polyglue_token context{};
        polyglue_token source{};
        polyglue_token token{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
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

        allocationsBeforeFailure = 0;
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
        allocationsBeforeFailure = -1;
        CHECK(fixture.destroys == 3 && fixture.signals == 1);
    }

    static void testObserverAllocationRollback() {
        Fixture fixture;
        polyglue_token context{};
        polyglue_token source{};
        polyglue_token token{};
        polyglue_token observer{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
        polyglue_notification notification{&fixture, notify, destroy};

        allocationsBeforeFailure = 2;
        const auto subscribed = polyglue_cancel_token_subscribe(token, &notification, &observer);
        allocationsBeforeFailure = -1;
        CHECK(subscribed == POLYGLUE_RESOURCE_EXHAUSTED && notification.data == &fixture && observer.ticket == 0);
        CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
        CHECK(fixture.signals == 0 && fixture.destroys == 0);
        CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void testValueAllocationRollback() {
        const std::uint8_t input[] = {0, 255};

        for (int remaining = 0; remaining < 3; ++remaining) {
            polyglue_token context{};
            polyglue_token owner{};
            CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);

            allocationsBeforeFailure = remaining;
            const auto copied = polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input, sizeof(input)}, &owner);
            allocationsBeforeFailure = -1;

            CHECK(copied == POLYGLUE_RESOURCE_EXHAUSTED && owner.ticket == 0);
            CHECK(polyglue_context_close(context) == POLYGLUE_OK);
            CHECK(polyglue_context_release(context) == POLYGLUE_OK);
        }

        polyglue_token context{};
        polyglue_token owner{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input, sizeof(input)}, &owner) == POLYGLUE_OK);

        allocationsBeforeFailure = 0;
        CHECK(polyglue_value_release(owner) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
        allocationsBeforeFailure = -1;
    }
};

}  // namespace polyglue::test

using polyglue::test::AsyncAllocationsTest;

void* operator new(std::size_t size) {
    if (AsyncAllocationsTest::allocationsBeforeFailure == 0) {
        throw std::bad_alloc();
    }

    if (AsyncAllocationsTest::allocationsBeforeFailure > 0) {
        --AsyncAllocationsTest::allocationsBeforeFailure;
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
    AsyncAllocationsTest::testRejectedCaptureAndStart();
    AsyncAllocationsTest::testNoAllocationsAfterAdmission();
    AsyncAllocationsTest::testObserverAllocationRollback();
    AsyncAllocationsTest::testValueAllocationRollback();
}
