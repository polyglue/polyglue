#include <polyglue/abi.h>
#include <polyglue/array.h>
#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/list.h>
#include <polyglue/value.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <latch>
#include <new>
#include <string>
#include <thread>
#include <vector>

namespace polyglue::bench {

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

// Counts the allocations a measured operation makes, so a baseline records allocations next to its time.
class AllocationCounter {
   public:
    static inline std::atomic<std::uint64_t> count{0};

    static void* allocate(std::size_t size) {
        count.fetch_add(1, std::memory_order_relaxed);
        auto* memory = std::malloc(size == 0 ? 1 : size);

        if (memory == nullptr) {
            throw std::bad_alloc();
        }

        return memory;
    }
};

// Times one bridge path many times and records the median and tail per operation, its throughput, its allocations and data copies per operation, the queue it keeps and what it leaves alive. The numbers are evidence for later thresholds, never a pass or fail gate.
class BridgeBench {
   public:
    struct Case {
        const char* name;
        void (*prepare)();
        void (*operation)();
        void (*finish)();
    };

    static int run(int count, char** arguments) {
        const auto* output = count > 1 ? arguments[1] : nullptr;
        const std::uint64_t samples = count > 2 ? std::strtoull(arguments[2], nullptr, 10) : 2001;
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == POLYGLUE_OK);
        std::string json = "{\"build\":\"" + std::string(POLYGLUE_BENCH_BUILD) + "\",\"platform\":\"" + platform() + "\",\"compiler\":\"" + escaped(__VERSION__) + "\",\"samples\":" + std::to_string(samples) + ",\"unit\":\"ns per operation\",\"cases\":[";

        // clang-format off
        const Case cases[] = {
            {"native virtual call", [] {}, [] { sink += native->call(7); }, [] {}},
            {"provider call through the C ABI", prepareProvider, [] { callProvider(); }, finishProvider},
            {"async start, inline completion and claim", prepareProvider, [] { asyncRoundTrip(); }, finishProvider},
            {"async round trip behind 64 waiting calls", prepareQueue, [] { advanceQueue(); }, finishQueue},
            {"text value copy, 1 KiB", [] {}, [] { copyValue(POLYGLUE_VALUE_UTF8, 1024); }, [] {}},
            {"int32 array copy, 1024 elements", [] {}, [] { copyArray(); }, [] {}},
            {"text list copy, 16 elements", [] {}, [] { copyList(); }, [] {}},
            {"bytes value copy, 64 KiB", [] {}, [] { copyValue(POLYGLUE_VALUE_BYTES, 65536); }, [] {}},
            {"DataRef share, 64 KiB", prepareData, [] { shareData(); }, finishData},
        };
        // clang-format on

        bool first = true;

        for (const auto& benchCase : cases) {
            const auto line = measure(benchCase, samples);
            json += (first ? "" : ",") + line;
            first = false;
        }

        json += "," + measureConcurrentClose(samples) + "]}\n";
        CHECK(polyglue_context_close(context, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context, nullptr) == POLYGLUE_OK);

        if (output != nullptr) {
            auto* file = std::fopen(output, "w");
            CHECK(file != nullptr);
            std::fputs(json.c_str(), file);
            std::fclose(file);
        }

        return EXIT_SUCCESS;
    }

   private:
    struct Native {
        virtual ~Native() = default;
        virtual std::uint64_t call(std::uint64_t value) = 0;
    };

    struct NativeImplementation final : Native {
        std::uint64_t call(std::uint64_t value) override {
            return value + 1;
        }
    };

    struct Table {
        polyglue_abi_header header;
        std::uint64_t(POLYGLUE_CALL* call)(void* cookie, std::uint64_t value);
    };

    struct Measurement {
        std::vector<double> timings;
        double operations;
        double elapsed;
        std::uint64_t allocations;
        std::uint64_t copies;
        std::uint64_t waitingOperations;
        std::uint64_t queuedBytes;
        std::int64_t retainedObjects;
        std::int64_t retainedBytes;
    };

    struct WaitingCall {
        polyglue_async_invocation invocation;
        polyglue_token operation;
    };

    static constexpr polyglue_contract_id contract{{77}};
    static constexpr std::size_t queueDepth = 64;
    static constexpr std::size_t closingCallers = 4;
    static inline polyglue_token context{};
    static inline polyglue_token provider{};
    static inline polyglue_token data{};
    static inline volatile std::uint64_t sink = 0;
    static inline Native* native = new NativeImplementation();
    static inline std::vector<std::uint8_t> payload = std::vector<std::uint8_t>(65536, 'a');
    static inline std::vector<std::int32_t> numbers = std::vector<std::int32_t>(1024, 7);
    static inline polyglue_async_invocation invocation{};
    static inline std::array<WaitingCall, queueDepth> waiting{};
    static inline std::size_t oldest = 0;

    static std::uint64_t POLYGLUE_CALL increment(void*, std::uint64_t value) {
        return value + 1;
    }

    static constexpr Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}, increment};

    static void POLYGLUE_CALL keep(void*) {}

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* started) {
        invocation = *started;
        return POLYGLUE_OK;
    }

    static polyglue_token createProvider(polyglue_token scope) {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, nullptr, keep, 0, nullptr};
        polyglue_token owner{};
        CHECK(polyglue_provider_create(scope, &descriptor, &owner, nullptr) == POLYGLUE_OK);
        return owner;
    }

    static polyglue_context_counts counts(polyglue_token scope) {
        polyglue_context_counts counts{};
        counts.header = {POLYGLUE_ABI_VERSION, sizeof(polyglue_context_counts)};
        CHECK(polyglue_context_counts_read(scope, &counts, nullptr) == POLYGLUE_OK);
        return counts;
    }

    static std::uint64_t dataCopies() {
        std::uint64_t copies = 0;
        std::uint64_t bytes = 0;
        polyglue_data_copy_count(&copies, &bytes);
        return copies;
    }

    static std::int64_t liveObjects(const polyglue_context_counts& counts) {
        return static_cast<std::int64_t>(counts.providers + counts.operations + counts.cancellations + counts.values + counts.references + counts.attachments + counts.streams + counts.data + counts.accessLeases);
    }

    static std::int64_t liveBytes(const polyglue_context_counts& counts) {
        return static_cast<std::int64_t>(counts.ownedBytes + counts.temporaryBytes + counts.queuedBytes);
    }

    static void prepareProvider() {
        provider = createProvider(context);
    }

    static void finishProvider() {
        CHECK(polyglue_provider_release(provider, nullptr) == POLYGLUE_OK);
    }

    static void callProvider() {
        polyglue_provider_call call{};
        CHECK(polyglue_provider_enter(provider, contract, sizeof(Table), &call, nullptr) == POLYGLUE_OK);
        sink += reinterpret_cast<const Table*>(call.table)->call(call.cookie, 7);
        CHECK(polyglue_provider_leave(call.pin, nullptr) == POLYGLUE_OK);
    }

    static WaitingCall startCall() {
        polyglue_async_payload arguments{&invocation, keep, sizeof(invocation)};
        polyglue_token prepared{};
        polyglue_token operation{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(Table), contract, enter, &arguments, &prepared, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == POLYGLUE_OK);
        return {invocation, operation};
    }

    static void finishCall(const WaitingCall& call) {
        polyglue_async_payload result{&invocation, keep, sizeof(invocation)};
        CHECK(polyglue_async_complete(call.invocation.completion, contract, POLYGLUE_OK, &result, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_execution_end(call.invocation.execution, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_execution_release(call.invocation.execution, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_completion_release(call.invocation.completion, nullptr) == POLYGLUE_OK);
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(call.operation, contract, &delivery, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_operation_release(call.operation, nullptr) == POLYGLUE_OK);
    }

    static void asyncRoundTrip() {
        finishCall(startCall());
    }

    static void prepareQueue() {
        prepareProvider();
        oldest = 0;

        for (auto& call : waiting) {
            call = startCall();
        }
    }

    // Finishes the oldest waiting call and starts another, so the queue keeps its depth while it is measured.
    static void advanceQueue() {
        finishCall(waiting[oldest]);
        waiting[oldest] = startCall();
        oldest = (oldest + 1) % queueDepth;
    }

    static void finishQueue() {
        for (const auto& call : waiting) {
            finishCall(call);
        }

        finishProvider();
    }

    static void copyValue(polyglue_value_kind kind, std::size_t size) {
        polyglue_token owner{};
        CHECK(polyglue_value_copy(context, kind, {payload.data(), size}, &owner, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_value_release(owner, nullptr) == POLYGLUE_OK);
    }

    static void copyArray() {
        polyglue_token owner{};
        CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_I32, {numbers.data(), numbers.size()}, &owner, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_value_release(owner, nullptr) == POLYGLUE_OK);
    }

    static void copyList() {
        polyglue_bytes_view items[16];

        for (auto& item : items) {
            item = {payload.data(), 32};
        }

        polyglue_token owner{};
        CHECK(polyglue_list_copy(context, POLYGLUE_LIST_UTF8, {items, 16}, &owner, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_value_release(owner, nullptr) == POLYGLUE_OK);
    }

    static void prepareData() {
        CHECK(polyglue_data_copy(context, {payload.data(), payload.size()}, &data, nullptr) == POLYGLUE_OK);
    }

    static void finishData() {
        CHECK(polyglue_data_release(data, nullptr) == POLYGLUE_OK);
    }

    // Sharing a DataRef retains the same storage, so the copy counter shows no copy, unlike the bytes value copy above.
    static void shareData() {
        polyglue_token shared{};
        CHECK(polyglue_data_retain(data, &shared, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_data_release(shared, nullptr) == POLYGLUE_OK);
    }

    static std::string platform() {
#if defined(__APPLE__)
        std::string system = "macOS";
#elif defined(__linux__)
        std::string system = "Linux";
#elif defined(_WIN32)
        std::string system = "Windows";
#else
        std::string system = "other";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
        return system + " arm64";
#else
        return system + " x86_64";
#endif
    }

    static std::string escaped(const char* text) {
        std::string result;

        for (const auto* character = text; *character != '\0'; ++character) {
            if (*character == '"' || *character == '\\') {
                result += '\\';
            }

            result += *character;
        }

        return result;
    }

    static std::string measure(const Case& benchCase, std::uint64_t samples) {
        constexpr int batch = 64;
        benchCase.prepare();

        for (int warm = 0; warm < batch * 4; ++warm) {
            benchCase.operation();
        }

        Measurement result{};
        result.timings.reserve(static_cast<std::size_t>(samples));
        const auto countsBefore = counts(context);
        const auto copiesBefore = dataCopies();
        const auto allocationsBefore = AllocationCounter::count.load();

        for (std::uint64_t sample = 0; sample < samples; ++sample) {
            const auto start = std::chrono::steady_clock::now();

            for (int index = 0; index < batch; ++index) {
                benchCase.operation();
            }

            const auto elapsed = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
            result.elapsed += elapsed;
            result.timings.push_back(elapsed / batch);
        }

        result.operations = static_cast<double>(samples) * batch;
        result.allocations = AllocationCounter::count.load() - allocationsBefore;
        result.copies = dataCopies() - copiesBefore;
        const auto countsAfter = counts(context);
        result.waitingOperations = countsAfter.operations;
        result.queuedBytes = countsAfter.queuedBytes;
        result.retainedObjects = liveObjects(countsAfter) - liveObjects(countsBefore);
        result.retainedBytes = liveBytes(countsAfter) - liveBytes(countsBefore);
        benchCase.finish();
        return report(benchCase.name, result);
    }

    // Calls the provider until the context closes, and then releases the owner this caller holds.
    static void callUntilClosed(polyglue_token owner, std::latch& calling) {
        polyglue_provider_call call{};
        CHECK(polyglue_provider_enter(owner, contract, sizeof(Table), &call, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_provider_leave(call.pin, nullptr) == POLYGLUE_OK);
        calling.count_down();
        auto status = polyglue_provider_enter(owner, contract, sizeof(Table), &call, nullptr);

        while (status == POLYGLUE_OK) {
            CHECK(polyglue_provider_leave(call.pin, nullptr) == POLYGLUE_OK);
            status = polyglue_provider_enter(owner, contract, sizeof(Table), &call, nullptr);
        }

        CHECK(status == POLYGLUE_CLOSED_CONTEXT);
        CHECK(polyglue_provider_release(owner, nullptr) == POLYGLUE_OK);
    }

    // Times the close of a context while other threads call into it, from the close until the last caller released its owner. Each sample closes a context of its own.
    static std::string measureConcurrentClose(std::uint64_t samples) {
        Measurement result{};
        result.timings.reserve(static_cast<std::size_t>(samples));
        result.operations = static_cast<double>(samples);
        const auto copiesBefore = dataCopies();

        for (std::uint64_t sample = 0; sample < samples; ++sample) {
            polyglue_token closing{};
            CHECK(polyglue_context_open(nullptr, &closing, nullptr) == POLYGLUE_OK);
            const auto owner = createProvider(closing);
            std::latch calling{closingCallers};
            std::vector<std::jthread> callers;
            callers.reserve(closingCallers);

            for (std::size_t index = 0; index < closingCallers; ++index) {
                polyglue_token retained{};
                CHECK(polyglue_provider_retain(owner, &retained, nullptr) == POLYGLUE_OK);

                // clang-format off
                callers.emplace_back([retained, &calling] { callUntilClosed(retained, calling); });
                // clang-format on
            }

            CHECK(polyglue_provider_release(owner, nullptr) == POLYGLUE_OK);
            calling.wait();
            const auto allocationsBefore = AllocationCounter::count.load();
            const auto start = std::chrono::steady_clock::now();
            const auto closed = polyglue_context_close(closing, nullptr);
            CHECK(closed == POLYGLUE_OK || closed == POLYGLUE_DRAIN_PENDING);
            CHECK(polyglue_context_await_closed(closing, 10000, nullptr) == POLYGLUE_OK);
            const auto elapsed = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
            result.allocations += AllocationCounter::count.load() - allocationsBefore;
            result.elapsed += elapsed;
            result.timings.push_back(elapsed);
            const auto left = counts(closing);
            result.retainedObjects += liveObjects(left);
            result.retainedBytes += liveBytes(left);
            callers.clear();
            CHECK(polyglue_context_release(closing, nullptr) == POLYGLUE_OK);
        }

        result.copies = dataCopies() - copiesBefore;
        return report("context close during 4 calling threads", result);
    }

    static std::string report(const char* name, Measurement& result) {
        std::sort(result.timings.begin(), result.timings.end());

        // clang-format off
        const auto at = [&result](double fraction) { return result.timings[static_cast<std::size_t>(fraction * static_cast<double>(result.timings.size() - 1))]; };
        // clang-format on

        const auto throughput = result.operations / result.elapsed * 1e9;
        const auto allocations = static_cast<double>(result.allocations) / result.operations;
        const auto copies = static_cast<double>(result.copies) / result.operations;
        const auto waitingOperations = static_cast<unsigned long long>(result.waitingOperations);
        const auto queuedBytes = static_cast<unsigned long long>(result.queuedBytes);
        const auto retainedObjects = static_cast<long long>(result.retainedObjects);
        const auto retainedBytes = static_cast<long long>(result.retainedBytes);
        std::printf("%-44s median %10.1f  p95 %10.1f  p99 %10.1f  per second %12.0f  allocations %6.2f  data copies %4.2f  waiting %3llu (%llu bytes)  retained %lld (%lld bytes)\n", name, at(0.5), at(0.95), at(0.99), throughput, allocations, copies, waitingOperations, queuedBytes, retainedObjects, retainedBytes);

        char line[512];
        std::snprintf(line, sizeof(line), "{\"name\":\"%s\",\"median\":%.1f,\"p95\":%.1f,\"p99\":%.1f,\"operationsPerSecond\":%.0f,\"allocations\":%.2f,\"dataCopies\":%.2f,\"waitingOperations\":%llu,\"queuedBytes\":%llu,\"retainedObjects\":%lld,\"retainedBytes\":%lld}", name, at(0.5), at(0.95), at(0.99), throughput, allocations, copies, waitingOperations, queuedBytes, retainedObjects, retainedBytes);
        return line;
    }
};

}  // namespace polyglue::bench

using polyglue::bench::AllocationCounter;

void* operator new(std::size_t size) {
    return AllocationCounter::allocate(size);
}

void* operator new[](std::size_t size) {
    return AllocationCounter::allocate(size);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

int main(int count, char** arguments) {
    return polyglue::bench::BridgeBench::run(count, arguments);
}
