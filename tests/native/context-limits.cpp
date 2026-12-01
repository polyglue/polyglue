#include <polyglue/abi.h>
#include <polyglue/cancellation.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <vector>

namespace polyglue::test {

class ContextLimitsTest {
   public:
    struct Table {
        polyglue_abi_header header;
    };

    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static polyglue_context_options options() {
        polyglue_context_options options{};
        options.header = {POLYGLUE_ABI_VERSION, sizeof(polyglue_context_options)};
        return options;
    }

    static polyglue_token open(const polyglue_context_options& options) {
        polyglue_token context{};
        require(polyglue_context_open(&options, &context) == POLYGLUE_OK);
        return context;
    }

    static void close(polyglue_token context) {
        require(polyglue_context_close(context) == POLYGLUE_OK);
        require(polyglue_context_await_closed(context, 1000) == POLYGLUE_OK);
        require(polyglue_context_release(context) == POLYGLUE_OK);
    }

    // Malformed options never open a context, and absent options leave every counter unbounded.
    static void rejectsMalformedOptions() {
        polyglue_token context{};
        auto options = ContextLimitsTest::options();
        options.providers.isSet = 2;
        require(polyglue_context_open(&options, &context) == POLYGLUE_INVALID_DESCRIPTOR && context.ticket == 0);

        options = ContextLimitsTest::options();
        options.values.reserved = 1;
        require(polyglue_context_open(&options, &context) == POLYGLUE_INVALID_DESCRIPTOR);

        options = ContextLimitsTest::options();
        options.header.structSize -= 8;
        require(polyglue_context_open(&options, &context) == POLYGLUE_INVALID_DESCRIPTOR);

        options = ContextLimitsTest::options();
        options.header.abiVersion += 1;
        require(polyglue_context_open(&options, &context) == POLYGLUE_INCOMPATIBLE_ABI);

        require(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        std::vector<polyglue_token> sources(64);

        for (auto& source : sources) {
            require(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        }

        for (const auto& source : sources) {
            require(polyglue_cancel_source_release(source) == POLYGLUE_OK);
        }

        close(context);
    }

    // A set limit is a positive count, so zero is malformed rather than a hidden meaning, and a limit of one admits exactly one object.
    static void zeroIsMalformedAndOneAdmitsOne() {
        polyglue_token context{};
        auto options = ContextLimitsTest::options();
        options.cancellations = {1, 0, 0};
        require(polyglue_context_open(&options, &context) == POLYGLUE_INVALID_DESCRIPTOR && context.ticket == 0);

        options.cancellations = {1, 0, 1};
        context = open(options);
        polyglue_token first{};
        polyglue_token second{};
        require(polyglue_cancel_source_create(context, &first) == POLYGLUE_OK);
        require(polyglue_cancel_source_create(context, &second) == POLYGLUE_RESOURCE_EXHAUSTED && second.ticket == 0);
        require(polyglue_cancel_source_release(first) == POLYGLUE_OK);
        require(polyglue_cancel_source_create(context, &second) == POLYGLUE_OK);
        require(polyglue_cancel_source_release(second) == POLYGLUE_OK);

        polyglue_token reference{};
        require(polyglue_context_reference(context, &reference) == POLYGLUE_OK);
        require(polyglue_context_reference_release(reference) == POLYGLUE_OK);
        close(context);
    }

    // Many threads race for a few provider slots. Exactly the limit succeeds, a refused provider keeps its cookie, and the counter returns to its baseline.
    static void concurrentReservationsStayExact() {
        constexpr std::uint64_t limit = 3;
        constexpr int threads = 8;
        constexpr int attempts = 50;
        auto options = ContextLimitsTest::options();
        options.providers = {1, 0, limit};
        const auto context = open(options);
        const Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}};
        const polyglue_contract_id contract{{7}};
        std::atomic<int> destructions{0};
        std::atomic<std::uint64_t> live{0};
        std::atomic<std::uint64_t> peak{0};
        std::atomic<int> exhausted{0};
        std::vector<std::thread> workers;

        for (int worker = 0; worker < threads; ++worker) {
            // clang-format off
            workers.emplace_back([&] {
                for (int attempt = 0; attempt < attempts; ++attempt) {
                    const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, &destructions, destroy, 0, nullptr};
                    polyglue_token owner{};
                    const auto status = polyglue_provider_create(context, &descriptor, &owner);

                    if (status == POLYGLUE_RESOURCE_EXHAUSTED) {
                        exhausted.fetch_add(1);
                        continue;
                    }

                    require(status == POLYGLUE_OK);
                    const auto now = live.fetch_add(1) + 1;
                    auto seen = peak.load();

                    while (now > seen && !peak.compare_exchange_weak(seen, now)) {
                    }

                    live.fetch_sub(1);
                    require(polyglue_provider_release(owner) == POLYGLUE_OK);
                }
            });
            // clang-format on
        }

        for (auto& worker : workers) {
            worker.join();
        }

        require(peak.load() <= limit);
        require(destructions.load() == threads * attempts - exhausted.load());

        std::array<polyglue_token, limit> owners{};
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, &destructions, destroy, 0, nullptr};

        for (auto& owner : owners) {
            require(polyglue_provider_create(context, &descriptor, &owner) == POLYGLUE_OK);
        }

        polyglue_token extra{};
        require(polyglue_provider_create(context, &descriptor, &extra) == POLYGLUE_RESOURCE_EXHAUSTED && extra.ticket == 0);

        for (const auto& owner : owners) {
            require(polyglue_provider_release(owner) == POLYGLUE_OK);
        }

        close(context);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::ContextLimitsTest::rejectsMalformedOptions();
    polyglue::test::ContextLimitsTest::zeroIsMalformedAndOneAdmitsOne();
    polyglue::test::ContextLimitsTest::concurrentReservationsStayExact();
    return 0;
}
