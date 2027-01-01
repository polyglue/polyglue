#include <polyglue/bridge.h>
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
        abi::AsyncInvocation invocation{};
        unsigned entries = 0;
        unsigned destroys = 0;
        unsigned signals = 0;
    };

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{21}};

    static void POLYGLUE_CALL noop(void*) {}

    static void POLYGLUE_CALL destroy(void* pointer) {
        ++static_cast<Fixture*>(pointer)->destroys;
    }

    static void POLYGLUE_CALL notify(void* pointer) {
        ++static_cast<Fixture*>(pointer)->signals;
    }

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        fixture.invocation = *invocation;
        ++fixture.entries;
        return Status::Ok;
    }

    static abi::Token bind(abi::Token context, Fixture& fixture) {
        abi::Token provider{};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &fixture, noop};
        CHECK(polyglue_provider_create(context, &descriptor, &provider, nullptr) == Status::Ok);
        return provider;
    }

    static void testRejectedCaptureAndStart() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto provider = bind(context, fixture);
        abi::Payload arguments{&fixture, destroy, sizeof(fixture)};
        abi::Token prepared{};

        allocationsBeforeFailure = 0;
        const auto captured = polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared, nullptr);
        allocationsBeforeFailure = -1;
        CHECK(captured == Status::ResourceExhausted && arguments.data == &fixture && prepared.ticket == 0);
        CHECK(fixture.destroys == 0);

        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(provider, nullptr) == Status::Ok);
        abi::Token operation{};

        allocationsBeforeFailure = 1;
        const auto started = polyglue_async_start(prepared, &operation, nullptr);
        allocationsBeforeFailure = -1;
        CHECK(started == Status::ResourceExhausted && operation.ticket == 0 && fixture.entries == 0);
        CHECK(fixture.destroys == 1);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::InvalidState);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void testNoAllocationsAfterAdmission() {
        Fixture fixture;
        abi::Token context{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        const auto provider = bind(context, fixture);
        abi::Payload arguments{&fixture, destroy, sizeof(fixture)};
        abi::Token prepared{};
        abi::Token operation{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(provider, nullptr) == Status::Ok);
        abi::Payload result{&fixture, destroy, sizeof(fixture)};
        abi::AsyncDelivery delivery{};
        abi::Notification notification{&fixture, notify, destroy};

        allocationsBeforeFailure = 0;
        CHECK(polyglue_async_watch(operation, &notification, nullptr) == Status::Ok);
        CHECK(polyglue_async_settle(fixture.invocation.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok);
        CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
        CHECK(polyglue_async_execution_end(fixture.invocation.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_execution_release(fixture.invocation.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_completion_release(fixture.invocation.completion, nullptr) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        allocationsBeforeFailure = -1;
        CHECK(fixture.destroys == 3 && fixture.signals == 1);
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
}
