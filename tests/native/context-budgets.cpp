#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace polyglue::test {

// The byte, access and root limits of a context admit exactly their maximum, a refusal changes nothing and every budget returns to its baseline.
class ContextBudgetsTest {
   public:
    struct Table {
        abi::AbiHeader header;
    };

    struct Job {
        abi::AsyncInvocation invocation{};
        std::atomic<int> destroyed{0};
    };

    static constexpr Table table{{abi::abiVersion, sizeof(Table)}};
    static constexpr abi::ContractId contract{{9}};

    static abi::ContextOptions options() {
        abi::ContextOptions options{};
        options.header = {abi::abiVersion, sizeof(abi::ContextOptions)};
        return options;
    }

    static abi::Token open(const abi::ContextOptions& options) {
        abi::Token context{};
        CHECK(polyglue_context_open(&options, &context, nullptr) == Status::Ok);
        return context;
    }

    static abi::ContextCounts counts(abi::Token context) {
        abi::ContextCounts counts{};
        counts.header = {abi::abiVersion, sizeof(abi::ContextCounts)};
        CHECK(polyglue_context_counts_read(context, &counts, nullptr) == Status::Ok);
        return counts;
    }

    // Every budget is empty again before the context closes.
    static void close(abi::Token context) {
        const auto left = counts(context);
        CHECK(left.ownedBytes == 0 && left.temporaryBytes == 0 && left.queuedBytes == 0 && left.accessLeases == 0);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_await_closed(context, 1000, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void POLYGLUE_CALL keep(void*) {}

    static void POLYGLUE_CALL count(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static void POLYGLUE_CALL deleteBytes(void* cookie, std::uint8_t*, std::uint64_t) {
        count(cookie);
    }

    static std::uint8_t POLYGLUE_CALL isCurrent(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL submit(void*, abi::Task) {
        return Status::ClosedAttachment;
    }

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        static_cast<Job*>(const_cast<void*>(invocation->arguments))->invocation = *invocation;
        return Status::Ok;
    }

    static void POLYGLUE_CALL finish(void* data) {
        static_cast<Job*>(data)->destroyed.fetch_add(1);
    }

    static abi::Token provider(abi::Token scope) {
        static int cookie = 0;
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table.header, &cookie, keep, 0, nullptr};
        abi::Token owner{};
        CHECK(polyglue_provider_create(scope, &descriptor, &owner, nullptr) == Status::Ok);
        return owner;
    }

    static abi::Token attach(abi::Token context) {
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, isCurrent, submit, nullptr};
        abi::Token attachment{};
        CHECK(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        return attachment;
    }

    static void release(abi::Token attachment) {
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
    }

    // Every budget refuses the same malformed limits as the object counters.
    static void rejectsMalformedLimits() {
        constexpr std::array fields{&abi::ContextOptions::ownedBytes, &abi::ContextOptions::temporaryBytes, &abi::ContextOptions::accessLeases, &abi::ContextOptions::attachmentRoots, &abi::ContextOptions::attachmentQueuedBytes, &abi::ContextOptions::streamQueuedBytes};

        for (const auto field : fields) {
            for (const auto& malformed : {abi::Limit{1, 0, 0}, abi::Limit{2, 0, 1}, abi::Limit{1, 1, 1}}) {
                auto limited = options();
                limited.*field = malformed;
                abi::Token context{};
                CHECK(polyglue_context_open(&limited, &context, nullptr) == Status::InvalidDescriptor && context.ticket == 0);
            }
        }
    }

    // Shared owners and slices add no bytes, lent memory belongs to its caller, and a refused adoption leaves the memory with the caller.
    static void ownedBytesCountEachBufferOnce() {
        auto limited = options();
        limited.ownedBytes = {1, 0, 100};
        const auto context = open(limited);
        abi::Token owner{};
        abi::Token slice{};
        abi::Token extra{};
        abi::Token lent{};
        CHECK(polyglue_data_allocate(context, 101, &owner, nullptr) == Status::ResourceExhausted && owner.ticket == 0);
        CHECK(polyglue_data_allocate(context, 60, &owner, nullptr) == Status::Ok);
        CHECK(polyglue_data_slice(owner, 10, 20, &slice, nullptr) == Status::Ok);
        CHECK(counts(context).ownedBytes == 60);

        std::array<std::uint8_t, 41> memory{};
        std::atomic<int> deleted{0};
        CHECK(polyglue_data_adopt(context, memory.data(), 41, deleteBytes, &deleted, &extra, nullptr) == Status::ResourceExhausted && extra.ticket == 0 && deleted == 0);
        CHECK(polyglue_data_copy(context, {memory.data(), 41}, &extra, nullptr) == Status::ResourceExhausted && extra.ticket == 0);
        CHECK(polyglue_data_adopt(context, memory.data(), 40, deleteBytes, &deleted, &extra, nullptr) == Status::Ok);
        CHECK(polyglue_data_lend(context, memory.data(), 41, 0, &lent, nullptr) == Status::Ok);
        CHECK(counts(context).ownedBytes == 100);

        CHECK(polyglue_data_revoke(lent, nullptr) == Status::Ok);
        CHECK(polyglue_data_release(extra, nullptr) == Status::Ok && deleted == 1);
        CHECK(polyglue_data_release(owner, nullptr) == Status::Ok);
        CHECK(counts(context).ownedBytes == 60);
        CHECK(polyglue_data_release(slice, nullptr) == Status::Ok);
        close(context);
    }

    // Many threads race for the bytes of a few buffers. The bytes in use never pass the limit.
    static void concurrentBytesStayWithinTheLimit() {
        constexpr std::uint64_t limit = 1000;
        auto limited = options();
        limited.ownedBytes = {1, 0, limit};
        limited.temporaryBytes = {1, 0, limit};
        const auto context = open(limited);
        const std::vector<std::uint8_t> input(300, 7);
        std::vector<std::thread> workers;

        for (int worker = 0; worker < 8; ++worker) {
            // clang-format off
            workers.emplace_back([&] {
                for (int attempt = 0; attempt < 200; ++attempt) {
                    abi::Token data{};
                    abi::Token value{};
                    const auto stored = polyglue_data_allocate(context, 300, &data, nullptr);
                    const auto captured = polyglue_value_copy(context, abi::valueBytes, {input.data(), input.size()}, &value, nullptr);
                    CHECK(stored == Status::Ok || stored == Status::ResourceExhausted);
                    CHECK(captured == Status::Ok || captured == Status::ResourceExhausted);

                    const auto used = counts(context);
                    CHECK(used.ownedBytes <= limit && used.temporaryBytes <= limit);
                    CHECK(stored != Status::Ok || polyglue_data_release(data, nullptr) == Status::Ok);
                    CHECK(captured != Status::Ok || polyglue_value_release(value, nullptr) == Status::Ok);
                }
            });
            // clang-format on
        }

        for (auto& worker : workers) {
            worker.join();
        }

        close(context);
    }

    // A lease, a call in progress and a read of a shared buffer each take one access, and each returns it.
    static void accessesCountUntilTheyEnd() {
        auto limited = options();
        limited.accessLeases = {1, 0, 1};
        const auto context = open(limited);
        const auto owner = provider(context);
        abi::Token lease{};
        abi::Token data{};
        abi::ProviderCall call{};
        CHECK(polyglue_data_allocate(context, 4, &data, nullptr) == Status::Ok);
        CHECK(polyglue_provider_lease(owner, 0, &lease, nullptr) == Status::Ok);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(Table), &call, nullptr) == Status::ResourceExhausted && call.pin.ticket == 0);

        const auto read = [](void*, abi::BytesView) -> abi::Status { return Status::Ok; };
        const auto write = [](void*, abi::MutableBytesView) -> abi::Status { return Status::Ok; };
        CHECK(polyglue_data_read(data, read, nullptr, nullptr) == Status::ResourceExhausted);
        CHECK(polyglue_data_write(data, write, nullptr, nullptr) == Status::ResourceExhausted);
        CHECK(counts(context).accessLeases == 1);

        CHECK(polyglue_provider_revoke(lease, nullptr) == Status::Ok);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(Table), &call, nullptr) == Status::Ok);
        CHECK(polyglue_data_read(data, read, nullptr, nullptr) == Status::ResourceExhausted);
        CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok);
        CHECK(polyglue_data_write(data, write, nullptr, nullptr) == Status::Ok && polyglue_data_read(data, read, nullptr, nullptr) == Status::Ok);
        CHECK(polyglue_data_release(data, nullptr) == Status::Ok && polyglue_provider_release(owner, nullptr) == Status::Ok);
        close(context);
    }

    // Each attachment has its own roots, and a refused provider keeps its cookie and takes no place in the context.
    static void rootsBelongToOneAttachment() {
        auto limited = options();
        limited.attachmentRoots = {1, 0, 1};
        const auto context = open(limited);
        const auto first = attach(context);
        const auto second = attach(context);
        const auto root = provider(first);
        std::atomic<int> destroyed{0};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table.header, &destroyed, count, 0, nullptr};
        abi::Token refused{};
        CHECK(polyglue_provider_create(first, &descriptor, &refused, nullptr) == Status::ResourceExhausted && refused.ticket == 0 && destroyed == 0);
        CHECK(counts(context).providers == 1);

        const auto other = provider(second);
        const auto free = provider(context);
        CHECK(polyglue_provider_release(root, nullptr) == Status::Ok);
        CHECK(polyglue_provider_create(first, &descriptor, &refused, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(refused, nullptr) == Status::Ok && destroyed == 1);
        CHECK(polyglue_provider_release(other, nullptr) == Status::Ok && polyglue_provider_release(free, nullptr) == Status::Ok);
        release(first);
        release(second);
        close(context);
    }

    // The arguments wait in the queue of the attachment until the execution ends. A refused start keeps its arguments, and a full queue never stops a completion.
    static void queuedArgumentsReturnWhenTheExecutionEnds() {
        auto limited = options();
        limited.attachmentQueuedBytes = {1, 0, 100};
        const auto context = open(limited);
        const auto attachment = attach(context);
        const auto owner = provider(attachment);
        Job job;
        Job refused;
        abi::AsyncPayload arguments{&job, finish, 100};
        abi::AsyncPayload extra{&refused, finish, 1};
        abi::Token prepared{};
        abi::Token operation{};
        abi::Token none{};
        CHECK(polyglue_async_prepare(context, owner, contract, sizeof(Table), contract, enter, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepare(context, owner, contract, sizeof(Table), contract, enter, &extra, &none, nullptr) == Status::ResourceExhausted);
        CHECK(none.ticket == 0 && extra.data == &refused && refused.destroyed == 0 && counts(context).operations == 1 && counts(context).queuedBytes == 100);
        CHECK(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok && polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);

        abi::AsyncPayload result{&refused, finish, 1000};
        CHECK(polyglue_async_complete(job.invocation.completion, contract, Status::Ok, &result, nullptr) == Status::Ok);
        CHECK(counts(context).queuedBytes == 100 && job.destroyed == 0);
        CHECK(polyglue_async_execution_end(job.invocation.execution, nullptr) == Status::Ok);
        CHECK(counts(context).queuedBytes == 0 && job.destroyed == 1);

        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operation, contract, &delivery, nullptr) == Status::Ok && delivery.status == Status::Ok);
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok, nullptr) == Status::Ok && polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok && refused.destroyed == 1);
        CHECK(polyglue_async_execution_release(job.invocation.execution, nullptr) == Status::Ok && polyglue_async_completion_release(job.invocation.completion, nullptr) == Status::Ok);
        CHECK(polyglue_async_operation_release(operation, nullptr) == Status::Ok);

        // An operation that never starts returns its bytes too.
        CHECK(polyglue_async_prepare(context, owner, contract, sizeof(Table), contract, enter, &extra, &none, nullptr) == Status::Ok && counts(context).queuedBytes == 1);
        CHECK(polyglue_async_prepared_release(none, nullptr) == Status::Ok && refused.destroyed == 2);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        release(attachment);
        close(context);
    }

    // A stream over its byte limit makes the producer wait for the size it needs, and only an item larger than the limit fails.
    static void streamBytesMakeTheProducerWait() {
        auto limited = options();
        limited.streamQueuedBytes = {1, 0, 100};
        const auto context = open(limited);
        std::atomic<int> destroyed{0};
        std::atomic<int> ready{0};
        abi::Token producer{};
        abi::Token source{};
        abi::Token subscription{};
        abi::StreamEvent event{};
        CHECK(polyglue_stream_create(context, 8, &producer, &source, nullptr) == Status::Ok && polyglue_stream_subscribe(source, &subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_request(subscription, 8, nullptr) == Status::Ok);

        const auto offer = [&](std::uint64_t size) {
            abi::AsyncPayload item{&destroyed, count, size};
            const auto status = polyglue_stream_offer(producer, &item, nullptr);
            CHECK((status == Status::Ok) == (item.data == nullptr));
            return static_cast<Status>(status);
        };
        const auto take = [&] {
            CHECK(polyglue_stream_take(subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamItem);
            event.item.destroy(event.item.data);
        };

        CHECK(offer(101) == Status::ResourceExhausted);
        CHECK(offer(30) == Status::Ok && offer(60) == Status::Ok && offer(50) == Status::NotReady);
        abi::Notification notification{&ready, count, keep};
        CHECK(polyglue_stream_producer_watch(producer, &notification, nullptr) == Status::Ok && ready == 0);

        // The first item frees too little, so the producer that tries again still waits.
        take();
        CHECK(ready == 1 && offer(50) == Status::NotReady);
        notification = {&ready, count, keep};
        CHECK(polyglue_stream_producer_watch(producer, &notification, nullptr) == Status::Ok && ready == 1);
        take();
        CHECK(ready == 2 && offer(50) == Status::Ok && offer(50) == Status::Ok && counts(context).queuedBytes == 100);

        // A cancelled stream drops its items and returns their bytes.
        CHECK(polyglue_stream_cancel(subscription, nullptr) == Status::Ok);
        CHECK(destroyed == 4 && counts(context).queuedBytes == 0);
        CHECK(polyglue_stream_release(producer, nullptr) == Status::Ok && polyglue_stream_release(source, nullptr) == Status::Ok && polyglue_stream_release(subscription, nullptr) == Status::Ok);
        close(context);
    }

    // A producer and a consumer on two threads pass every item through a queue that holds two of them, in order and without a loss.
    static void threadsLoseNoItem() {
        constexpr std::uint64_t items = 2000;
        auto limited = options();
        limited.streamQueuedBytes = {1, 0, 2 * sizeof(std::uint64_t)};
        const auto context = open(limited);
        abi::Token producer{};
        abi::Token source{};
        abi::Token subscription{};
        CHECK(polyglue_stream_create(context, 16, &producer, &source, nullptr) == Status::Ok && polyglue_stream_subscribe(source, &subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_request(subscription, items, nullptr) == Status::Ok);

        // clang-format off
        std::thread writer([&] {
            const auto destroy = [](void* data) { delete static_cast<std::uint64_t*>(data); };

            for (std::uint64_t value = 0; value < items; ++value) {
                abi::AsyncPayload item{new std::uint64_t(value), destroy, sizeof(value)};

                while (polyglue_stream_offer(producer, &item, nullptr) == Status::NotReady) {
                    std::atomic<int> ready{0};
                    abi::Notification notification{&ready, count, keep};
                    CHECK(polyglue_stream_producer_watch(producer, &notification, nullptr) == Status::Ok);

                    while (ready == 0) {
                        std::this_thread::yield();
                    }
                }

                CHECK(item.data == nullptr);
            }

            CHECK(polyglue_stream_end(producer, Status::Ok, nullptr) == Status::Ok);
        });
        // clang-format on

        std::uint64_t expected = 0;

        for (;;) {
            abi::StreamEvent event{};
            const auto status = polyglue_stream_take(subscription, &event, nullptr);
            CHECK(counts(context).queuedBytes <= 2 * sizeof(std::uint64_t));

            if (status == Status::NotReady) {
                std::this_thread::yield();
                continue;
            }

            CHECK(status == Status::Ok);

            if (event.kind == abi::streamEnd) {
                break;
            }

            CHECK(*static_cast<std::uint64_t*>(event.item.data) == expected++);
            event.item.destroy(event.item.data);
        }

        writer.join();
        CHECK(expected == items);
        CHECK(polyglue_stream_release(producer, nullptr) == Status::Ok && polyglue_stream_release(source, nullptr) == Status::Ok && polyglue_stream_release(subscription, nullptr) == Status::Ok);
        close(context);
    }
};

}  // namespace polyglue::test

int main() {
    using Test = polyglue::test::ContextBudgetsTest;
    Test::rejectsMalformedLimits();
    Test::ownedBytesCountEachBufferOnce();
    Test::concurrentBytesStayWithinTheLimit();
    Test::accessesCountUntilTheyEnd();
    Test::rootsBelongToOneAttachment();
    Test::queuedArgumentsReturnWhenTheExecutionEnds();
    Test::streamBytesMakeTheProducerWait();
    Test::threadsLoseNoItem();
    return 0;
}
