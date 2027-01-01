#include <polyglue/abi.h>
#include <polyglue/value.h>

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
        abi::AbiHeader header;
    };

    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static abi::ContextOptions options() {
        abi::ContextOptions options{};
        options.header = {abi::abiVersion, sizeof(abi::ContextOptions)};
        return options;
    }

    static abi::Token open(const abi::ContextOptions& options) {
        abi::Token context{};
        require(polyglue_context_open(&options, &context, nullptr) == Status::Ok);
        return context;
    }

    static void close(abi::Token context) {
        require(polyglue_context_close(context, nullptr) == Status::Ok);
        require(polyglue_context_await_closed(context, 1000, nullptr) == Status::Ok);
        require(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static abi::Status copyText(abi::Token context, abi::Token& owner) {
        static char text = 'a';
        abi::Payload memory{&text, [](void*) {}, sizeof(text)};
        return polyglue_value_adopt(context, &memory, &owner, nullptr);
    }

    static abi::ContextCounts counts(abi::Token context) {
        abi::ContextCounts counts{};
        counts.header = {abi::abiVersion, sizeof(abi::ContextCounts)};
        require(polyglue_context_counts_read(context, &counts, nullptr) == Status::Ok);
        return counts;
    }

    // The counts follow each creation and release, so a check can prove that a kind returns to its baseline, and a malformed header or an unknown context reads nothing.
    static void countsFollowEveryCreationAndRelease() {
        const auto context = open(options());
        require(counts(context).values == 0);
        std::vector<abi::Token> texts(3);

        for (auto& text : texts) {
            require(copyText(context, text) == Status::Ok);
        }

        require(counts(context).values == 3);

        for (const auto& text : texts) {
            require(polyglue_value_release(text, nullptr) == Status::Ok);
        }

        const auto released = counts(context);
        require(released.values == 0 && released.providers == 0 && released.data == 0);

        abi::ContextCounts malformed{};
        malformed.header = {abi::abiVersion, sizeof(abi::ContextCounts) - 8};
        require(polyglue_context_counts_read(context, &malformed, nullptr) == Status::InvalidDescriptor);
        malformed.header = {abi::abiVersion + 1, sizeof(abi::ContextCounts)};
        require(polyglue_context_counts_read(context, &malformed, nullptr) == Status::IncompatibleAbi);
        require(polyglue_context_counts_read(context, nullptr, nullptr) == Status::InvalidArgument);
        malformed.header = {abi::abiVersion, sizeof(abi::ContextCounts)};
        require(polyglue_context_counts_read(abi::Token{}, &malformed, nullptr) != Status::Ok);
        close(context);
    }

    // Malformed options never open a context, and absent options leave every counter unbounded.
    static void rejectsMalformedOptions() {
        abi::Token context{};
        auto options = ContextLimitsTest::options();
        options.providers.isSet = 2;
        require(polyglue_context_open(&options, &context, nullptr) == Status::InvalidDescriptor && context.ticket == 0);

        options = ContextLimitsTest::options();
        options.values.reserved = 1;
        require(polyglue_context_open(&options, &context, nullptr) == Status::InvalidDescriptor);

        options = ContextLimitsTest::options();
        options.header.structSize -= 8;
        require(polyglue_context_open(&options, &context, nullptr) == Status::InvalidDescriptor);

        options = ContextLimitsTest::options();
        options.header.abiVersion += 1;
        require(polyglue_context_open(&options, &context, nullptr) == Status::IncompatibleAbi);

        require(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        std::vector<abi::Token> texts(64);

        for (auto& text : texts) {
            require(copyText(context, text) == Status::Ok);
        }

        for (const auto& text : texts) {
            require(polyglue_value_release(text, nullptr) == Status::Ok);
        }

        close(context);
    }

    // A set limit is a positive count, so zero is malformed rather than a hidden meaning, and a limit of one admits exactly one object.
    static void zeroIsMalformedAndOneAdmitsOne() {
        abi::Token context{};
        auto options = ContextLimitsTest::options();
        options.values = {1, 0, 0};
        require(polyglue_context_open(&options, &context, nullptr) == Status::InvalidDescriptor && context.ticket == 0);

        options.values = {1, 0, 1};
        context = open(options);
        abi::Token first{};
        abi::Token second{};
        require(copyText(context, first) == Status::Ok);
        require(copyText(context, second) == Status::ResourceExhausted && second.ticket == 0);
        require(polyglue_value_release(first, nullptr) == Status::Ok);
        require(copyText(context, second) == Status::Ok);
        require(polyglue_value_release(second, nullptr) == Status::Ok);

        abi::Token reference{};
        require(polyglue_context_reference(context, &reference, nullptr) == Status::Ok);
        require(polyglue_context_reference_release(reference, nullptr) == Status::Ok);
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
        const Table table{{abi::abiVersion, sizeof(Table)}};
        const abi::ContractId contract{{7}};
        std::atomic<int> destructions{0};
        std::atomic<std::uint64_t> live{0};
        std::atomic<std::uint64_t> peak{0};
        std::atomic<int> exhausted{0};
        std::vector<std::thread> workers;

        for (int worker = 0; worker < threads; ++worker) {
            // clang-format off
            workers.emplace_back([&] {
                for (int attempt = 0; attempt < attempts; ++attempt) {
                    const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table.header, &destructions, destroy, 0, nullptr};
                    abi::Token owner{};
                    const auto status = polyglue_provider_create(context, &descriptor, &owner, nullptr);

                    if (status == Status::ResourceExhausted) {
                        exhausted.fetch_add(1);
                        continue;
                    }

                    require(status == Status::Ok);
                    const auto now = live.fetch_add(1) + 1;
                    auto seen = peak.load();

                    while (now > seen && !peak.compare_exchange_weak(seen, now)) {
                    }

                    live.fetch_sub(1);
                    require(polyglue_provider_release(owner, nullptr) == Status::Ok);
                }
            });
            // clang-format on
        }

        for (auto& worker : workers) {
            worker.join();
        }

        require(peak.load() <= limit);
        require(destructions.load() == threads * attempts - exhausted.load());

        std::array<abi::Token, limit> owners{};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table.header, &destructions, destroy, 0, nullptr};

        for (auto& owner : owners) {
            require(polyglue_provider_create(context, &descriptor, &owner, nullptr) == Status::Ok);
        }

        abi::Token extra{};
        require(polyglue_provider_create(context, &descriptor, &extra, nullptr) == Status::ResourceExhausted && extra.ticket == 0);

        for (const auto& owner : owners) {
            require(polyglue_provider_release(owner, nullptr) == Status::Ok);
        }

        close(context);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::ContextLimitsTest::countsFollowEveryCreationAndRelease();
    polyglue::test::ContextLimitsTest::rejectsMalformedOptions();
    polyglue::test::ContextLimitsTest::zeroIsMalformedAndOneAdmitsOne();
    polyglue::test::ContextLimitsTest::concurrentReservationsStayExact();
    return 0;
}
