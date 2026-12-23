#include <polyglue/abi.h>
#include <polyglue/array.h>
#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/list.h>
#include <polyglue/value.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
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

// Times one bridge path many times and records the median and tail per operation, with allocations and data copies per operation. The numbers are evidence for later thresholds, never a pass or fail gate.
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

        json += "]}\n";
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

    static constexpr polyglue_contract_id contract{{77}};
    static inline polyglue_token context{};
    static inline polyglue_token provider{};
    static inline polyglue_token data{};
    static inline volatile std::uint64_t sink = 0;
    static inline Native* native = new NativeImplementation();
    static inline std::vector<std::uint8_t> payload = std::vector<std::uint8_t>(65536, 'a');
    static inline std::vector<std::int32_t> numbers = std::vector<std::int32_t>(1024, 7);
    static inline polyglue_async_invocation invocation{};

    static std::uint64_t POLYGLUE_CALL increment(void*, std::uint64_t value) {
        return value + 1;
    }

    static constexpr Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}, increment};

    static void POLYGLUE_CALL keep(void*) {}

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* started) {
        invocation = *started;
        return POLYGLUE_OK;
    }

    static void prepareProvider() {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, nullptr, keep, 0, nullptr};
        CHECK(polyglue_provider_create(context, &descriptor, &provider, nullptr) == POLYGLUE_OK);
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

    static void asyncRoundTrip() {
        polyglue_async_payload arguments{&invocation, keep, sizeof(invocation)};
        polyglue_token prepared{};
        polyglue_token operation{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(Table), contract, enter, &arguments, &prepared, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == POLYGLUE_OK);
        polyglue_async_payload result{&invocation, keep, sizeof(invocation)};
        CHECK(polyglue_async_complete(invocation.completion, contract, POLYGLUE_OK, &result, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_execution_end(invocation.execution, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_execution_release(invocation.execution, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_completion_release(invocation.completion, nullptr) == POLYGLUE_OK);
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_delivery_release(delivery.owner, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_operation_release(operation, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == POLYGLUE_OK);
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

        std::vector<double> timings;
        timings.reserve(static_cast<std::size_t>(samples));
        std::uint64_t copiesBefore = 0;
        std::uint64_t bytesBefore = 0;
        polyglue_data_copy_count(&copiesBefore, &bytesBefore);
        const auto allocationsBefore = AllocationCounter::count.load();

        for (std::uint64_t sample = 0; sample < samples; ++sample) {
            const auto start = std::chrono::steady_clock::now();

            for (int index = 0; index < batch; ++index) {
                benchCase.operation();
            }

            const auto elapsed = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
            timings.push_back(elapsed / batch);
        }

        const auto operations = static_cast<double>(samples) * batch;
        const auto allocations = static_cast<double>(AllocationCounter::count.load() - allocationsBefore) / operations;
        std::uint64_t copiesAfter = 0;
        std::uint64_t bytesAfter = 0;
        polyglue_data_copy_count(&copiesAfter, &bytesAfter);
        benchCase.finish();

        std::sort(timings.begin(), timings.end());
        const auto at = [&timings](double fraction) { return timings[static_cast<std::size_t>(fraction * static_cast<double>(timings.size() - 1))]; };
        const auto copies = static_cast<double>(copiesAfter - copiesBefore) / operations;
        std::printf("%-44s median %10.1f  p95 %10.1f  p99 %10.1f  allocations %6.2f  data copies %4.2f\n", benchCase.name, at(0.5), at(0.95), at(0.99), allocations, copies);

        char line[512];
        std::snprintf(line, sizeof(line), "{\"name\":\"%s\",\"median\":%.1f,\"p95\":%.1f,\"p99\":%.1f,\"allocations\":%.2f,\"dataCopies\":%.2f}", benchCase.name, at(0.5), at(0.95), at(0.99), allocations, copies);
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
