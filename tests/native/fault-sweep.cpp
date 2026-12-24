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
#include <string>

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
        abi::Token context{};
        abi::Token provider{};
        abi::Token first{};
        abi::Token second{};
        abi::Token prepared{};
        abi::Token runtime{};
        abi::Token attachment{};
        abi::Token transfer{};
        unsigned destroys = 0;
        unsigned signals = 0;
        unsigned entries = 0;
        abi::AsyncInvocation invocation{};
        abi::AsyncPayload payload{};
        abi::Notification notification{};
    };

    struct Scenario {
        const char* name;
        void (*prepare)(Fixture&);
        abi::Status (*act)(Fixture&);
        void (*rejected)(Fixture&);
        void (*release)(Fixture&);
    };

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{47}};
    static constexpr std::uint8_t bytes[] = {0, 1, 2, 3, 254, 255};
    static inline std::uint8_t buffer[] = {1, 2, 3};
    static constexpr char text[] = "fault sweep \xc3\xa9";
    static constexpr std::int32_t numbers[] = {-1, 0, 1, 2147483647};
    static constexpr char identity[] = "fault_sweep_service";

    static void POLYGLUE_CALL count(void* pointer) {
        ++static_cast<Fixture*>(pointer)->destroys;
    }

    static void POLYGLUE_CALL countData(void* pointer, std::uint8_t*, std::uint64_t) {
        count(pointer);
    }

    static void POLYGLUE_CALL signal(void* pointer) {
        ++static_cast<Fixture*>(pointer)->signals;
    }

    static void POLYGLUE_CALL keep(void*) {}

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        auto& fixture = *static_cast<Fixture*>(invocation->cookie);
        fixture.invocation = *invocation;
        ++fixture.entries;
        return Status::Ok;
    }

    static abi::ServiceKey key() {
        return {{reinterpret_cast<const std::uint8_t*>(identity), sizeof(identity) - 1}, contract, sizeof(table)};
    }

    static abi::ProviderDescriptor descriptor(Fixture& fixture) {
        return {{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &fixture, count, 0, nullptr};
    }

    static void open(Fixture& fixture) {
        CHECK(polyglue_context_open(nullptr, &fixture.context, nullptr) == Status::Ok);
    }

    static void openWithProvider(Fixture& fixture) {
        open(fixture);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.context, &created, &fixture.provider, nullptr) == Status::Ok);
    }

    static void openWithSource(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_cancel_source_create(fixture.context, &fixture.provider, nullptr) == Status::Ok);
    }

    static void openWithToken(Fixture& fixture) {
        openWithSource(fixture);
        CHECK(polyglue_cancel_source_token(fixture.provider, &fixture.second, nullptr) == Status::Ok);
        fixture.notification = {&fixture, signal, count};
    }

    static void openWithStream(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_stream_create(fixture.context, 2, &fixture.provider, &fixture.second, nullptr) == Status::Ok);
    }

    static void openWithSubscription(Fixture& fixture) {
        openWithStream(fixture);
        CHECK(polyglue_stream_subscribe(fixture.second, &fixture.first, nullptr) == Status::Ok && polyglue_stream_request(fixture.first, 1, nullptr) == Status::Ok);
        fixture.payload = {&fixture, count, sizeof(fixture)};
    }

    static void releaseStream(Fixture& fixture) {
        releaseToken(fixture.first, polyglue_stream_release);
        releaseToken(fixture.second, polyglue_stream_release);
        releaseToken(fixture.provider, polyglue_stream_release);
    }

    // A context with a live stream closes to DrainPending, which is its success.
    static abi::Status closeContext(Fixture& fixture) {
        const auto status = polyglue_context_close(fixture.context, nullptr);
        return status == Status::DrainPending ? Status::Ok : status;
    }

    // A rejected close leaves the context open, so its stream still takes an item.
    static void contextStillOpen(Fixture& fixture) {
        CHECK(polyglue_stream_offer(fixture.provider, &fixture.payload, nullptr) == Status::Ok && fixture.payload.data == nullptr);
    }

    static void openWithPrepared(Fixture& fixture) {
        openWithProvider(fixture);
        fixture.payload = {&fixture, count, sizeof(fixture)};
        CHECK(polyglue_async_prepare(fixture.context, fixture.provider, contract, sizeof(table), contract, enter, &fixture.payload, &fixture.prepared, nullptr) == Status::Ok);
    }

    static std::uint8_t POLYGLUE_CALL current(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL submit(void*, abi::Task task) {
        task.run(task.data);
        return Status::Ok;
    }

    static abi::Executor executor(Fixture& fixture) {
        return {{abi::abiVersion, sizeof(abi::Executor)}, &fixture, current, submit, count};
    }

    static void openWithRuntimeProvider(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_runtime_context(&fixture.runtime, nullptr) == Status::Ok);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.runtime, &created, &fixture.provider, nullptr) == Status::Ok);
    }

    // A service slot holds only implementations of the process runtime, and its observations belong to that runtime too.
    static void openWithService(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_runtime_context(&fixture.runtime, nullptr) == Status::Ok);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.runtime, &created, &fixture.provider, nullptr) == Status::Ok);
        CHECK(polyglue_service_set(key(), fixture.provider, nullptr) == Status::Ok);
        fixture.notification = {&fixture, signal, count};
    }

    static void openWithObservers(Fixture& fixture) {
        openWithService(fixture);
        observe(fixture, fixture.runtime, key(), fixture.first);
        observe(fixture, fixture.runtime, key(), fixture.second);
    }

    static void observe(Fixture& fixture, abi::Token scope, abi::ServiceKey service, abi::Token& observation) {
        abi::Notification notification{&fixture, signal, keep};
        CHECK(polyglue_service_observe(scope, service, &notification, &observation, nullptr) == Status::Ok);
    }

    static void releaseObservers(Fixture& fixture) {
        releaseToken(fixture.first, polyglue_service_observation_close);
        releaseToken(fixture.second, polyglue_service_observation_close);
        CHECK(polyglue_service_clear(key(), nullptr) == Status::Ok);
        releaseToken(fixture.provider, polyglue_provider_release);
    }

    // A rejected notify reaches nobody, and the next one still reaches everybody.
    static void observersStillListen(Fixture& fixture) {
        CHECK(fixture.signals == 0);
        CHECK(polyglue_service_notify(key(), nullptr) == Status::Ok && fixture.signals == 2);
    }

    static abi::ServiceKey otherKey() {
        return {{reinterpret_cast<const std::uint8_t*>(identity), sizeof(identity) - 2}, contract, sizeof(table)};
    }

    // One host that implements two observed services and observes one of them itself.
    static void openWithHostedServices(Fixture& fixture) {
        open(fixture);
        CHECK(polyglue_runtime_context(&fixture.runtime, nullptr) == Status::Ok);
        const auto owner = executor(fixture);
        CHECK(polyglue_context_attach(fixture.runtime, &owner, abi::entryAnyThread, &fixture.attachment, nullptr) == Status::Ok);
        const auto created = descriptor(fixture);
        CHECK(polyglue_provider_create(fixture.attachment, &created, &fixture.provider, nullptr) == Status::Ok);
        CHECK(polyglue_service_set(key(), fixture.provider, nullptr) == Status::Ok && polyglue_service_set(otherKey(), fixture.provider, nullptr) == Status::Ok);
        releaseToken(fixture.provider, polyglue_provider_release);
        observe(fixture, fixture.runtime, key(), fixture.first);
        observe(fixture, fixture.runtime, otherKey(), fixture.second);
        observe(fixture, fixture.attachment, otherKey(), fixture.transfer);
    }

    static bool contains(abi::ServiceKey service) {
        std::uint8_t present = 0;
        CHECK(polyglue_service_contains(service, &present, nullptr) == Status::Ok);
        return present != 0;
    }

    // A rejected close leaves the attachment open with both of its services.
    static void hostStillAttached(Fixture& fixture) {
        CHECK(fixture.signals == 0 && fixture.destroys == 0 && contains(key()) && contains(otherKey()));
    }

    static void releaseHostedServices(Fixture& fixture) {
        CHECK(polyglue_attachment_close(fixture.attachment, nullptr) == Status::Ok);
        CHECK(fixture.signals == 2 && !contains(key()) && !contains(otherKey()));
        releaseToken(fixture.attachment, polyglue_attachment_release);
        releaseToken(fixture.first, polyglue_service_observation_close);
        releaseToken(fixture.second, polyglue_service_observation_close);
        releaseToken(fixture.transfer, polyglue_service_observation_close);
    }

    // A provider of the context and a second attachment that receives transfers of it.
    static void openWithDestination(Fixture& fixture) {
        openWithProvider(fixture);
        const auto owner = executor(fixture);
        CHECK(polyglue_context_attach(fixture.context, &owner, abi::entryOwnerThread, &fixture.attachment, nullptr) == Status::Ok);
    }

    static void openWithTransfer(Fixture& fixture) {
        openWithDestination(fixture);
        CHECK(polyglue_transfer_create(fixture.provider, fixture.attachment, &fixture.transfer, nullptr) == Status::Ok);
    }

    // A rejected claim leaves the transfer available, so its holder abandons it, and a successful claim retired it.
    static void releaseTransfer(Fixture& fixture) {
        const auto abandoned = polyglue_transfer_abandon(fixture.transfer, nullptr);
        CHECK(abandoned == (fixture.first.ticket == 0 ? Status::Ok : Status::StaleHandle));
        fixture.transfer = {};
        releaseToken(fixture.first, polyglue_provider_release);
        releaseToken(fixture.provider, polyglue_provider_release);
        CHECK(polyglue_attachment_close(fixture.attachment, nullptr) == Status::Ok);
        releaseToken(fixture.attachment, polyglue_attachment_release);
    }

    static abi::ContextOptions traced() {
        abi::ContextOptions options{};
        options.header = {abi::abiVersion, sizeof(abi::ContextOptions)};
        options.traceEnabled = 1;
        return options;
    }

    static void releaseToken(abi::Token& token, abi::Status (*release)(abi::Token, abi::ErrorDetails**)) {
        if (token.ticket != 0) {
            CHECK(release(token, nullptr) == Status::Ok);
            token = {};
        }
    }

    static void finish(Fixture& fixture) {
        releaseToken(fixture.prepared, polyglue_async_prepared_release);

        if (fixture.context.ticket != 0) {
            CHECK(polyglue_context_close(fixture.context, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(fixture.context, nullptr) == Status::Ok);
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
            {"context open", [](Fixture&) {}, [](Fixture& f) { return polyglue_context_open(nullptr, &f.context, nullptr); }, [](Fixture& f) { CHECK(f.context.ticket == 0); }, [](Fixture&) {}},
            {"traced context open", [](Fixture&) {}, [](Fixture& f) { const auto options = traced(); return polyglue_context_open(&options, &f.context, nullptr); }, [](Fixture& f) { CHECK(f.context.ticket == 0); }, [](Fixture&) {}},
            {"provider create", open, [](Fixture& f) { const auto created = descriptor(f); return polyglue_provider_create(f.context, &created, &f.first, nullptr); }, providerKept, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); }},
            {"provider retain", openWithProvider, [](Fixture& f) { return polyglue_provider_retain(f.provider, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"provider weaken", openWithProvider, [](Fixture& f) { return polyglue_provider_weaken(f.provider, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_weak_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"bytes value copy", open, [](Fixture& f) { return polyglue_value_copy(f.context, abi::valueBytes, {bytes, sizeof(bytes)}, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"text value copy", open, [](Fixture& f) { return polyglue_value_copy(f.context, abi::valueUtf8, {reinterpret_cast<const std::uint8_t*>(text), sizeof(text) - 1}, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"array copy", open, [](Fixture& f) { return polyglue_array_copy(f.context, abi::scalarI32, {numbers, 4}, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"text list copy", open, [](Fixture& f) { const abi::BytesView items[] = {{reinterpret_cast<const std::uint8_t*>(text), 5}, {nullptr, 0}, {reinterpret_cast<const std::uint8_t*>(text), sizeof(text) - 1}}; return polyglue_list_copy(f.context, abi::listUtf8, {items, 3}, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_value_release); }},
            {"data allocate", open, [](Fixture& f) { return polyglue_data_allocate(f.context, 64, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_data_release); }},
            {"data copy", open, [](Fixture& f) { return polyglue_data_copy(f.context, {bytes, sizeof(bytes)}, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_data_release); }},
            {"data adopt", open, [](Fixture& f) { return polyglue_data_adopt(f.context, buffer, sizeof(buffer), countData, &f, &f.first, nullptr); }, providerKept, [](Fixture& f) { releaseToken(f.first, polyglue_data_release); }},
            {"data lend", open, [](Fixture& f) { return polyglue_data_lend(f.context, buffer, sizeof(buffer), 0, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { if (f.first.ticket != 0) { CHECK(polyglue_data_revoke(f.first, nullptr) == Status::Ok); f.first = {}; } }},
            {"cancellation source create", open, [](Fixture& f) { return polyglue_cancel_source_create(f.context, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_source_release); }},
            {"cancellation token", openWithSource, [](Fixture& f) { return polyglue_cancel_source_token(f.provider, &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_token_release); releaseToken(f.provider, polyglue_cancel_source_release); }},
            {"cancellation subscribe", openWithToken, [](Fixture& f) { return polyglue_cancel_token_subscribe(f.second, &f.notification, &f.first, nullptr); }, notificationKept, [](Fixture& f) { releaseToken(f.first, polyglue_cancel_observer_release); releaseToken(f.second, polyglue_cancel_token_release); releaseToken(f.provider, polyglue_cancel_source_release); }},
            {"stream create", open, [](Fixture& f) { return polyglue_stream_create(f.context, 4, &f.first, &f.second, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_stream_release); releaseToken(f.second, polyglue_stream_release); }},
            {"stream subscribe", openWithStream, [](Fixture& f) { return polyglue_stream_subscribe(f.second, &f.first, nullptr); }, [](Fixture& f) { CHECK(f.first.ticket == 0); }, [](Fixture& f) { releaseToken(f.first, polyglue_stream_release); releaseToken(f.second, polyglue_stream_release); releaseToken(f.provider, polyglue_stream_release); }},
            {"stream offer", openWithSubscription, [](Fixture& f) { return polyglue_stream_offer(f.provider, &f.payload, nullptr); }, contextStillOpen, releaseStream},
            {"context close", openWithSubscription, closeContext, contextStillOpen, releaseStream},
            {"async prepare", openWithProvider, [](Fixture& f) { f.payload = {&f, count, sizeof(f)}; return polyglue_async_prepare(f.context, f.provider, contract, sizeof(table), contract, enter, &f.payload, &f.first, nullptr); }, [](Fixture& f) { CHECK(f.first.ticket == 0 && f.payload.data == &f && f.destroys == 0); }, [](Fixture& f) { releaseToken(f.first, polyglue_async_prepared_release); releaseToken(f.provider, polyglue_provider_release); }},
            {"async start", openWithPrepared, [](Fixture& f) { return polyglue_async_start(f.prepared, &f.first, nullptr); }, payloadKept, [](Fixture& f) { completeStarted(f); releaseToken(f.provider, polyglue_provider_release); }},
            {"transfer create", openWithDestination, [](Fixture& f) { return polyglue_transfer_create(f.provider, f.attachment, &f.transfer, nullptr); }, [](Fixture& f) { CHECK(f.transfer.ticket == 0 && f.destroys == 0); }, [](Fixture& f) { if (f.transfer.ticket != 0) { CHECK(polyglue_transfer_abandon(f.transfer, nullptr) == Status::Ok); f.transfer = {}; } releaseToken(f.provider, polyglue_provider_release); CHECK(polyglue_attachment_close(f.attachment, nullptr) == Status::Ok); releaseToken(f.attachment, polyglue_attachment_release); }},
            {"transfer claim", openWithTransfer, [](Fixture& f) { return polyglue_transfer_claim(f.transfer, f.attachment, &f.first, nullptr); }, providerKept, releaseTransfer},
            {"context attach", open, [](Fixture& f) { const auto owner = executor(f); return polyglue_context_attach(f.context, &owner, abi::entryOwnerThread, &f.first, nullptr); }, providerKept, [](Fixture& f) { if (f.first.ticket != 0) { CHECK(polyglue_attachment_close(f.first, nullptr) == Status::Ok); releaseToken(f.first, polyglue_attachment_release); } }},
            {"runtime attachment", openWithRuntimeProvider, [](Fixture& f) { return polyglue_runtime_attachment(&f.first, nullptr); }, nothingPublished, [](Fixture& f) { f.first = {}; CHECK(polyglue_runtime_attachment_close(0, nullptr) == Status::Ok); releaseToken(f.provider, polyglue_provider_release); }},
            {"service set", openWithRuntimeProvider, [](Fixture& f) { return polyglue_service_set(key(), f.provider, nullptr); }, [](Fixture& f) { uint8_t present = 1; CHECK(polyglue_service_contains(key(), &present, nullptr) == Status::Ok && present == 0 && f.destroys == 0); }, [](Fixture& f) { CHECK(polyglue_service_clear(key(), nullptr) == Status::Ok); releaseToken(f.provider, polyglue_provider_release); }},
            {"service get", openWithService, [](Fixture& f) { return polyglue_service_get(key(), &f.first, nullptr); }, nothingPublished, [](Fixture& f) { releaseToken(f.first, polyglue_provider_release); CHECK(polyglue_service_clear(key(), nullptr) == Status::Ok); releaseToken(f.provider, polyglue_provider_release); }},
            {"service observe", openWithService, [](Fixture& f) { return polyglue_service_observe(f.runtime, key(), &f.notification, &f.first, nullptr); }, notificationKept, [](Fixture& f) { releaseToken(f.first, polyglue_service_observation_close); CHECK(polyglue_service_clear(key(), nullptr) == Status::Ok); releaseToken(f.provider, polyglue_provider_release); }},
            {"service notify", openWithObservers, [](Fixture&) { return polyglue_service_notify(key(), nullptr); }, observersStillListen, releaseObservers},
            {"attachment close", openWithHostedServices, [](Fixture& f) { return polyglue_attachment_close(f.attachment, nullptr); }, hostStillAttached, releaseHostedServices},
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
            abi::AsyncPayload result{&fixture, keep, sizeof(fixture)};
            CHECK(polyglue_async_complete(fixture.invocation.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
            CHECK(polyglue_async_execution_end(fixture.invocation.execution, nullptr) == Status::Ok);
            CHECK(polyglue_async_execution_release(fixture.invocation.execution, nullptr) == Status::Ok);
            CHECK(polyglue_async_completion_release(fixture.invocation.completion, nullptr) == Status::Ok);
            abi::AsyncDelivery delivery{};
            CHECK(polyglue_async_delivery_claim(fixture.first, contract, &delivery, nullptr) == Status::Ok);
            CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
        }

        releaseToken(fixture.first, polyglue_async_operation_release);
    }

    static inline const char* currentScenario = "";
    static inline long currentPoint = -1;

    static void runOnce(const Scenario& scenario) {
        Fixture fixture;
        scenario.prepare(fixture);
        const auto status = scenario.act(fixture);

        if (status != Status::Ok) {
            std::fprintf(stderr, "%s: returned %s without an injected failure\n", scenario.name, polyglue_status_name(status));
        }

        CHECK(status == Status::Ok);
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
                CHECK(status == Status::Ok);
                scenario.release(fixture);
                finish(fixture);
                CHECK(FaultInjector::live.load() == baseline);
                return point;
            }

            if (status != Status::ResourceExhausted) {
                std::fprintf(stderr, "%s: allocation point %ld returned %s\n", scenario.name, point, polyglue_status_name(status));
            }

            CHECK(status == Status::ResourceExhausted);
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

    // A stream always ends, cancels and releases, also without memory, so neither side waits forever for the other.
    static void verifyStreamEndsWithoutMemory() {
        for (unsigned mode = 0; mode < 4; ++mode) {
            Fixture fixture;
            openWithSubscription(fixture);
            CHECK(polyglue_stream_offer(fixture.provider, &fixture.payload, nullptr) == Status::Ok);
            FaultInjector::arm(0);
            const auto status = mode == 0 ? polyglue_stream_end(fixture.provider, Status::ProviderFailed, nullptr) : mode == 1 ? polyglue_stream_cancel(fixture.first, nullptr)
                                                                                                                               : polyglue_stream_release(mode == 2 ? fixture.provider : fixture.first, nullptr);
            const auto fired = FaultInjector::disarm();
            CHECK(!fired && status == Status::Ok);

            if (mode >= 2) {
                (mode == 2 ? fixture.provider : fixture.first) = {};
            }

            releaseStream(fixture);
            CHECK(fixture.destroys == 1);
            finish(fixture);
        }
    }

    static inline long creationPoint = 0;

    // Fails without details, so the runtime composes the explanation itself while memory runs out.
    static abi::Status POLYGLUE_CALL failCreation(abi::ErrorDetails**) {
        FaultInjector::arm(creationPoint);
        return Status::ProviderFailed;
    }

    // A creation settles even when memory runs out after its creator returned, so a later call answers instead of waiting for it.
    static void verifyCreationSettlesWithoutMemory() {
        for (auto fired = true; fired; ++creationPoint) {
            const auto name = "fault_sweep_creation_" + std::to_string(creationPoint);
            const abi::ServiceKey service{{reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}, contract, sizeof(table)};
            CHECK(polyglue_service_declare_function(service, abi::serviceLanguageSwift, {reinterpret_cast<const std::uint8_t*>("app.Implementation"), 18}, failCreation, nullptr, nullptr) == Status::Ok);
            abi::Token reference{};
            abi::ProviderCall call{};
            CHECK(polyglue_service_get(service, &reference, nullptr) == Status::Ok);
            const auto failed = polyglue_provider_enter(reference, contract, sizeof(table), &call, nullptr);
            fired = FaultInjector::disarm();
            CHECK(failed == (fired ? Status::ResourceExhausted : Status::ProviderFailed));
            CHECK(polyglue_provider_enter(reference, contract, sizeof(table), &call, nullptr) == Status::MissingService);
            CHECK(polyglue_provider_release(reference, nullptr) == Status::Ok);
        }

        CHECK(creationPoint > 1);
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

        verifyStreamEndsWithoutMemory();
        verifyCreationSettlesWithoutMemory();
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
