#include <polyglue/abi.h>
#include <polyglue/array.h>
#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/list.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <new>

namespace polyglue::test {

// Counts every allocation the process makes and fails the one an armed sweep selects, so each allocation point of an operation is reached in turn.
class FaultInjector {
   public:
    static inline std::atomic<long> live{0};
    static inline thread_local long remaining = -1;
    static inline thread_local bool fired = false;

    static void arm(long point) noexcept {
        fired = false;
        remaining = point;
    }

    static bool disarm() noexcept {
        remaining = -1;
        return fired;
    }

    static void* allocate(std::size_t size) noexcept {
        if (remaining == 0) {
            remaining = -1;
            fired = true;
            return nullptr;
        }

        if (remaining > 0) {
            --remaining;
        }

        auto* memory = std::malloc(size == 0 ? 1 : size);

        if (memory != nullptr) {
            live.fetch_add(1, std::memory_order_relaxed);
        }

        return memory;
    }

    static void release(void* memory) noexcept {
        if (memory == nullptr) {
            return;
        }

        live.fetch_sub(1, std::memory_order_relaxed);
        std::free(memory);
    }
};

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

// Each scenario prepares its own state, runs one fallible operation under the injector and releases what the operation produced.
class FaultSweep {
   public:
    struct Fixture {
        polyglue_token context{};
        polyglue_token provider{};
        polyglue_token first{};
        polyglue_token second{};
        polyglue_token prepared{};
        polyglue_token runtime{};
        unsigned destroys = 0;
        unsigned signals = 0;
        unsigned entries = 0;
        polyglue_async_invocation invocation{};
        polyglue_async_payload payload{};
        polyglue_notification notification{};
    };

    struct Scenario {
        const char* name;
        void (*prepare)(Fixture&);
        polyglue_status (*act)(Fixture&);
        void (*rejected)(Fixture&);
        void (*release)(Fixture&);
    };

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    static constexpr polyglue_contract_id contract{{47}};
    static constexpr std::uint8_t bytes[] = {0, 1, 2, 3, 254, 255};
    static constexpr char text[] = "fault sweep \xc3\xa9";
    static constexpr std::int32_t numbers[] = {-1, 0, 1, 2147483647};
    static constexpr char identity[] = "fault_sweep_service";

    static void POLYGLUE_CALL count(void* pointer) {
        ++static_cast<Fixture*>(pointer)->destroys;
    }

    static void POLYGLUE_CALL signal(void* pointer) {
        ++static_cast<Fixture*>(pointer)->signals;
    }

    static void POLYGLUE_CALL keep(void*) {}

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        fixture.invocation = *invocation;
        ++fixture.entries;
        return POLYGLUE_OK;
    }

    static polyglue_service_key key() {
        return {{reinterpret_cast<const std::uint8_t*>(identity), sizeof(identity) - 1}, contract, sizeof(table)};
    }

    static polyglue_provider_descriptor descriptor(Fixture& fixture) {
        return {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &fixture, count, 0, nullptr};
    }

    static void open(Fixture& fixture) {
        CHECK(polyglue_context_open(nullptr, &fixture.context) == POLYGLUE_OK);
    }

    static void openWithProvider(Fixture& fixture) {
        open(fixture);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.context, &created, &fixture.provider) == POLYGLUE_OK);
    }

    static void openWithSource(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_cancel_source_create(fixture.context, &fixture.provider) == POLYGLUE_OK);
    }

    static void openWithToken(Fixture& fixture) {
        openWithSource(fixture);
        CHECK(polyglue_cancel_source_token(fixture.provider, &fixture.second) == POLYGLUE_OK);
        fixture.notification = {&fixture, signal, count};
    }

    static void openWithStream(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_stream_create(fixture.context, 2, &fixture.provider, &fixture.second) == POLYGLUE_OK);
    }

    static void openWithPrepared(Fixture& fixture) {
        openWithProvider(fixture);
        fixture.payload = {&fixture, count};
        CHECK(polyglue_async_prepare(fixture.context, fixture.provider, contract, sizeof(table), contract, enter, &fixture.payload, &fixture.prepared) == POLYGLUE_OK);
    }

    static std::uint8_t POLYGLUE_CALL current(void*) {
        return 1;
    }

    static polyglue_status POLYGLUE_CALL submit(void*, polyglue_task task) {
        task.run(task.data);
        return POLYGLUE_OK;
    }

    static polyglue_executor executor(Fixture& fixture) {
        return {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, &fixture, current, submit, count};
    }

    static void openWithRuntimeProvider(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_runtime_context(&fixture.runtime) == POLYGLUE_OK);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.runtime, &created, &fixture.provider) == POLYGLUE_OK);
    }

    // A service slot holds only implementations of the process runtime, and its observations belong to that runtime too.
    static void openWithService(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_runtime_context(&fixture.runtime) == POLYGLUE_OK);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.runtime, &created, &fixture.provider) == POLYGLUE_OK);
        CHECK(polyglue_service_set(key(), fixture.provider) == POLYGLUE_OK);
        fixture.notification = {&fixture, signal, count};
    }

    static void releaseToken(polyglue_token& token, polyglue_status (*release)(polyglue_token)) {
        if (token.ticket != 0) {
            CHECK(release(token) == POLYGLUE_OK);
            token = {};
        }
    }

    static void finish(Fixture& fixture) {
        releaseToken(fixture.prepared, polyglue_async_prepared_release);

        if (fixture.context.ticket != 0) {
            CHECK(polyglue_context_close(fixture.context) == POLYGLUE_OK);
            CHECK(polyglue_context_release(fixture.context) == POLYGLUE_OK);
        }
    }

    static void nothingPublished(Fixture& fixture) {
        CHECK(fixture.first.ticket == 0 && fixture.second.ticket == 0);
    }

    static void providerKept(Fixture& fixture) {
        CHECK(fixture.first.ticket == 0 && fixture.destroys == 0);
    }

    static void notificationKept(Fixture& fixture) {
        CHECK(fixture.first.ticket == 0 && fixture.destroys == 0 && fixture.signals == 0 && fixture.notification.data == &fixture);
    }

    static void payloadKept(Fixture& fixture) {
        CHECK(fixture.first.ticket == 0 && fixture.entries == 0);
    }

    static const Scenario* scenarios(std::size_t& size) {
        // clang-format off
        static const Scenario all[] = {
            {"context open", [](Fixture&) {}, [](Fixture& f) { return polyglue_context_open(nullptr, &f.context); }, [](Fixture& f) { CHECK(f.context.ticket == 0); }, [](Fixture&) {}},
            {"provider create", open, [](Fixture& f) { const auto created = descriptor(f); return polyglue_provider_create(f.context, &created, &f.first); }, providerKept, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); }},
            {"provider retain", openWithProvider, [](Fixture& f) { return polyglue_provider_retain(f.provider, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"provider weaken", openWithProvider, [](Fixture& f) { return polyglue_provider_weaken(f.provider, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_weak_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"bytes value copy", open, [](Fixture& f) { return polyglue_value_copy(f.context, POLYGLUE_VALUE_BYTES, {bytes, sizeof(bytes)}, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"text value copy", open, [](Fixture& f) { return polyglue_value_copy(f.context, POLYGLUE_VALUE_UTF8, {reinterpret_cast<const std::uint8_t*>(text), sizeof(text) - 1}, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"array copy", open, [](Fixture& f) { return polyglue_array_copy(f.context, POLYGLUE_SCALAR_I32, {numbers, 4}, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"text list copy", open, [](Fixture& f) { const polyglue_bytes_view items[] = {{reinterpret_cast<const std::uint8_t*>(text), 5}, {nullptr, 0}, {reinterpret_cast<const std::uint8_t*>(text), sizeof(text) - 1}}; return polyglue_list_copy(f.context, POLYGLUE_LIST_UTF8, {items, 3}, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"data allocate", open, [](Fixture& f) { return polyglue_data_allocate(f.context, 64, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_data_release); }},
            {"data copy", open, [](Fixture& f) { return polyglue_data_copy(f.context, {bytes, sizeof(bytes)}, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_data_release); }},
            {"cancellation source create", open, [](Fixture& f) { return polyglue_cancel_source_create(f.context, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_source_release); }},
            {"cancellation token", openWithSource, [](Fixture& f) { return polyglue_cancel_source_token(f.provider, &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_token_release); releaseToken(f.provider, polyglue_cancel_source_release); }},
            {"cancellation subscribe", openWithToken, [](Fixture& f) { return polyglue_cancel_token_subscribe(f.second, &f.notification, &f.first); }, notificationKept, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_observer_release); releaseToken(f.second, polyglue_cancel_token_release); releaseToken(f.provider, polyglue_cancel_source_release); }},
            {"stream create", open, [](Fixture& f) { return polyglue_stream_create(f.context, 4, &f.first, &f.second); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_stream_release); releaseToken(f.second, polyglue_stream_release); }},
            {"stream subscribe", openWithStream, [](Fixture& f) { return polyglue_stream_subscribe(f.second, &f.first); }, [](Fixture& f) { CHECK(f.first.ticket == 0); }, [](Fixture& f) { releaseToken(f.first, polyglue_stream_release); releaseToken(f.second, polyglue_stream_release); releaseToken(f.provider, polyglue_stream_release); }},
            {"async prepare", openWithProvider, [](Fixture& f) { f.payload = {&f, count}; return polyglue_async_prepare(f.context, f.provider, contract, sizeof(table), contract, enter, &f.payload, &f.first); }, [](Fixture& f) { CHECK(f.first.ticket == 0 && f.payload.data == &f && f.destroys == 0); }, [](Fixture& f) { releaseToken(f.first, polyglue_async_prepared_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"async start", openWithPrepared, [](Fixture& f) { return polyglue_async_start(f.prepared, &f.first); }, payloadKept, [](Fixture& f) { completeStarted(f); releaseToken(f.provider, polyglue_provider_release); }},
            {"context attach", open, [](Fixture& f) { const auto owner = executor(f); return polyglue_context_attach(f.context, &owner, &f.first); }, providerKept, [](Fixture& f) { if (f.first.ticket != 0) { CHECK(polyglue_attachment_close(f.first) == POLYGLUE_OK); releaseToken(f.first, polyglue_attachment_release); } }},
            {"service set", openWithRuntimeProvider, [](Fixture& f) { return polyglue_service_set(key(), f.provider); }, [](Fixture& f) { uint8_t present = 1; CHECK(polyglue_service_contains(key(), &present) == POLYGLUE_OK && present == 0 && f.destroys == 0); }, [](Fixture& f) { CHECK(polyglue_service_clear(key()) == POLYGLUE_OK); releaseToken(f.provider, polyglue_provider_release); }},
            {"service get", openWithService, [](Fixture& f) { return polyglue_service_get(key(), &f.first); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); CHECK(polyglue_service_clear(key()) == POLYGLUE_OK); releaseToken(f.provider, polyglue_provider_release); }},
            {"service observe", openWithService, [](Fixture& f) { return polyglue_service_observe(f.runtime, key(), &f.notification, &f.first); }, notificationKept, [](Fixture& f) { releaseToken(f.first, polyglue_service_observation_close); CHECK(polyglue_service_clear(key()) == POLYGLUE_OK); releaseToken(f.provider, polyglue_provider_release); }},
        };
        // clang-format on

        size = sizeof(all) / sizeof(all[0]);
        return all;
    }

    // A started operation that reached its provider is completed and released, so the sweep's baseline includes no live operation.
    static void completeStarted(Fixture& fixture) {
        if (fixture.first.ticket == 0) {
            return;
        }

        if (fixture.entries != 0) {
            polyglue_async_payload result{&fixture, keep};
            CHECK(polyglue_async_complete(fixture.invocation.completion, contract, POLYGLUE_OK, &result) == POLYGLUE_OK);
            CHECK(polyglue_async_execution_end(fixture.invocation.execution) == POLYGLUE_OK);
            CHECK(polyglue_async_execution_release(fixture.invocation.execution) == POLYGLUE_OK);
            CHECK(polyglue_async_completion_release(fixture.invocation.completion) == POLYGLUE_OK);
            polyglue_async_delivery delivery{};
            CHECK(polyglue_async_delivery_claim(fixture.first, contract, &delivery) == POLYGLUE_OK);
            CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
        }

        releaseToken(fixture.first, polyglue_async_operation_release);
    }

    static inline const char* currentScenario = "";
    static inline long currentPoint = -1;

    static void runOnce(const Scenario& scenario) {
        Fixture fixture;
        scenario.prepare(fixture);
        const auto status = scenario.act(fixture);

        if (status != POLYGLUE_OK) {
            std::fprintf(stderr, "%s: returned %s without an injected failure\n", scenario.name, polyglue_status_name(status));
        }

        CHECK(status == POLYGLUE_OK);
        scenario.release(fixture);
        finish(fixture);
    }

    static long sweep(const Scenario& scenario) {
        currentScenario = scenario.name;
        currentPoint = -1;
        runOnce(scenario);
        runOnce(scenario);

        for (long point = 0;; ++point) {
            currentPoint = point;
            const auto baseline = FaultInjector::live.load();
            Fixture fixture;
            scenario.prepare(fixture);

            FaultInjector::arm(point);
            const auto status = scenario.act(fixture);
            const auto fired = FaultInjector::disarm();

            if (!fired) {
                CHECK(status == POLYGLUE_OK);
                scenario.release(fixture);
                finish(fixture);
                CHECK(FaultInjector::live.load() == baseline);
                return point;
            }

            if (status != POLYGLUE_RESOURCE_EXHAUSTED) {
                std::fprintf(stderr, "%s: allocation point %ld returned %s\n", scenario.name, point, polyglue_status_name(status));
            }

            CHECK(status == POLYGLUE_RESOURCE_EXHAUSTED);
            scenario.rejected(fixture);
            scenario.release(fixture);
            finish(fixture);

            if (FaultInjector::live.load() != baseline) {
                std::fprintf(stderr, "%s: allocation point %ld left %ld live allocations\n", scenario.name, point, FaultInjector::live.load() - baseline);
            }

            CHECK(FaultInjector::live.load() == baseline);
        }
    }

    // An exception that escapes the C ABI ends the process, so the handler names the scenario and allocation point that let it out.
    static void terminated() {
        std::fprintf(stderr, "%s: allocation point %ld let an exception escape the C ABI\n", currentScenario, currentPoint);
        std::abort();
    }

    static int run() {
        std::set_terminate(FaultSweep::terminated);
        std::size_t size = 0;
        const auto* all = scenarios(size);
        long points = 0;

        for (std::size_t index = 0; index < size; ++index) {
            const auto reached = sweep(all[index]);
            CHECK(reached > 0);
            std::printf("%-28s %ld allocation points\n", all[index].name, reached);
            points += reached;
        }

        std::printf("Fault sweep passed: %zu operations, %ld injected failures\n", size, points);
        return EXIT_SUCCESS;
    }
};

}  // namespace polyglue::test

using polyglue::test::FaultInjector;

void* operator new(std::size_t size) {
    auto* memory = FaultInjector::allocate(size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void* operator new[](std::size_t size) {
    auto* memory = FaultInjector::allocate(size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return FaultInjector::allocate(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return FaultInjector::allocate(size);
}

void operator delete(void* memory) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory) noexcept {
    FaultInjector::release(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    FaultInjector::release(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    FaultInjector::release(memory);
}

int main() {
    return polyglue::test::FaultSweep::run();
}
