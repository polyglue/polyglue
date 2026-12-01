#include <polyglue/stream.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace polyglue::test {

class StreamEngineTest {
   public:
#define CHECK(condition)                                                                 \
        do {                                                                                 \
            if (!(condition)) {                                                              \
                std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
                std::abort();                                                                \
            }                                                                                \
        } while (0)

    static inline std::atomic<int> destroyed{0};
    static inline std::atomic<int> signals{0};
    static inline std::atomic<int> dropped{0};

    static void POLYGLUE_CALL destroyItem(void* data) {
        delete static_cast<std::uint64_t*>(data);
        ++destroyed;
    }

    static void POLYGLUE_CALL signal(void*) {
        ++signals;
    }

    static void POLYGLUE_CALL drop(void*) {
        ++dropped;
    }

    static polyglue_async_payload item(std::uint64_t value) {
        return {new std::uint64_t(value), destroyItem};
    }

    static std::uint64_t valueOf(const polyglue_stream_event& event) {
        const auto value = *static_cast<std::uint64_t*>(event.item.data);
        event.item.destroy(event.item.data);
        return value;
    }

    struct Stream {
        polyglue_token context{};
        polyglue_token producer{};
        polyglue_token source{};
        polyglue_token subscription{};

        explicit Stream(std::uint32_t capacity) {
            CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
            CHECK(polyglue_stream_create(context, capacity, &producer, &source) == POLYGLUE_OK);
        }

        void finish() {
            CHECK(polyglue_stream_release(producer) == POLYGLUE_OK && polyglue_stream_release(source) == POLYGLUE_OK);

            if (subscription.ticket != 0) {
                CHECK(polyglue_stream_release(subscription) == POLYGLUE_OK);
            }

            CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
        }
    };

    static void testAnEmptyStreamCompletesBeforeItsFirstItem() {
        Stream stream(POLYGLUE_STREAM_DEFAULT_CAPACITY);
        polyglue_token second{};
        polyglue_stream_event event{};
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == POLYGLUE_OK);
        CHECK(polyglue_stream_subscribe(stream.source, &second) == POLYGLUE_INVALID_STATE && second.ticket == 0);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_NOT_READY);
        CHECK(polyglue_stream_end(stream.producer, POLYGLUE_OK) == POLYGLUE_OK && polyglue_stream_end(stream.producer, POLYGLUE_OK) == POLYGLUE_INVALID_STATE);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_INVALID_STATE);
        CHECK(polyglue_stream_request(stream.subscription, 1) == POLYGLUE_INVALID_STATE);
        stream.finish();
    }

    static void testDemandAndCapacityBoundALosslessProducer() {
        Stream stream(2);
        auto first = item(1);
        polyglue_stream_event event{};
        CHECK(polyglue_stream_offer(stream.producer, &first) == POLYGLUE_NOT_READY && first.data != nullptr);
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == POLYGLUE_OK);
        CHECK(polyglue_stream_offer(stream.producer, &first) == POLYGLUE_NOT_READY);
        CHECK(polyglue_stream_request(stream.subscription, 0) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_stream_request(stream.subscription, 3) == POLYGLUE_OK);
        CHECK(polyglue_stream_request(stream.subscription, UINT64_MAX) == POLYGLUE_INVALID_ARGUMENT);

        polyglue_notification consumer{&signals, signal, drop};
        CHECK(polyglue_stream_watch(stream.subscription, &consumer) == POLYGLUE_OK && signals == 0);
        CHECK(polyglue_stream_offer(stream.producer, &first) == POLYGLUE_OK && first.data == nullptr && signals == 1);
        auto second = item(2);
        auto third = item(3);
        CHECK(polyglue_stream_offer(stream.producer, &second) == POLYGLUE_OK);
        CHECK(polyglue_stream_offer(stream.producer, &third) == POLYGLUE_NOT_READY);

        polyglue_notification producer{&signals, signal, drop};
        CHECK(polyglue_stream_producer_watch(stream.producer, &producer) == POLYGLUE_OK && signals == 1);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_ITEM && valueOf(event) == 1);
        CHECK(signals == 2 && dropped == 2);
        CHECK(polyglue_stream_offer(stream.producer, &third) == POLYGLUE_OK);
        CHECK(polyglue_stream_end(stream.producer, POLYGLUE_OK) == POLYGLUE_OK);
        auto late = item(4);
        CHECK(polyglue_stream_offer(stream.producer, &late) == POLYGLUE_INVALID_STATE);
        late.destroy(late.data);

        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_OK && valueOf(event) == 2);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_OK && valueOf(event) == 3);
        CHECK(polyglue_stream_take(stream.subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
        stream.finish();
    }

    static void testFailureAndCancellationReleasePendingItems() {
        destroyed = 0;
        Stream failing(4);
        polyglue_stream_event event{};
        CHECK(polyglue_stream_subscribe(failing.source, &failing.subscription) == POLYGLUE_OK && polyglue_stream_request(failing.subscription, 4) == POLYGLUE_OK);

        for (std::uint64_t value = 0; value < 2; ++value) {
            auto next = item(value);
            CHECK(polyglue_stream_offer(failing.producer, &next) == POLYGLUE_OK);
        }

        CHECK(polyglue_stream_end(failing.producer, POLYGLUE_PROVIDER_FAILED) == POLYGLUE_OK && destroyed == 2);
        CHECK(polyglue_stream_take(failing.subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_PROVIDER_FAILED);
        failing.finish();

        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription) == POLYGLUE_OK && polyglue_stream_request(cancelled.subscription, 4) == POLYGLUE_OK);
        auto queued = item(7);
        CHECK(polyglue_stream_offer(cancelled.producer, &queued) == POLYGLUE_OK);
        polyglue_notification consumer{&signals, signal, drop};
        const auto before = signals.load();
        CHECK(polyglue_stream_take(cancelled.subscription, &event) == POLYGLUE_OK && valueOf(event) == 7);
        CHECK(polyglue_stream_watch(cancelled.subscription, &consumer) == POLYGLUE_OK);
        auto pending = item(8);
        destroyed = 0;
        CHECK(polyglue_stream_cancel(cancelled.subscription) == POLYGLUE_OK && polyglue_stream_cancel(cancelled.subscription) == POLYGLUE_INVALID_STATE);
        CHECK(signals == before && polyglue_stream_offer(cancelled.producer, &pending) == POLYGLUE_CANCELLED && pending.data != nullptr);
        pending.destroy(pending.data);
        CHECK(polyglue_stream_take(cancelled.subscription, &event) == POLYGLUE_CANCELLED);
        CHECK(polyglue_stream_end(cancelled.producer, POLYGLUE_OK) == POLYGLUE_CANCELLED);
        cancelled.finish();
    }

    static void testReleasedTicketsAbandonCancelAndFailTheStream() {
        Stream abandoned(4);
        auto offered = item(1);
        CHECK(polyglue_stream_release(abandoned.source) == POLYGLUE_OK);
        CHECK(polyglue_stream_offer(abandoned.producer, &offered) == POLYGLUE_CANCELLED);
        offered.destroy(offered.data);
        CHECK(polyglue_context_close(abandoned.context) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_stream_release(abandoned.producer) == POLYGLUE_OK && polyglue_stream_release(abandoned.producer) == POLYGLUE_STALE_HANDLE);
        CHECK(polyglue_context_close(abandoned.context) == POLYGLUE_OK && polyglue_context_release(abandoned.context) == POLYGLUE_OK);

        Stream orphaned(4);
        polyglue_stream_event event{};
        CHECK(polyglue_stream_subscribe(orphaned.source, &orphaned.subscription) == POLYGLUE_OK);
        CHECK(polyglue_stream_release(orphaned.producer) == POLYGLUE_OK);
        CHECK(polyglue_stream_take(orphaned.subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_PROVIDER_FAILED);
        CHECK(polyglue_stream_take(orphaned.producer, &event) == POLYGLUE_WRONG_HANDLE_KIND);
        CHECK(polyglue_stream_release(orphaned.source) == POLYGLUE_OK && polyglue_stream_release(orphaned.subscription) == POLYGLUE_OK);
        CHECK(polyglue_context_close(orphaned.context) == POLYGLUE_OK && polyglue_context_release(orphaned.context) == POLYGLUE_OK);
    }

    struct Signal {
        std::mutex mutex;
        std::condition_variable changed;
        bool ready = false;

        void wait() {
            std::unique_lock lock(mutex);
            changed.wait(lock, [this] { return ready; });
            ready = false;
        }
    };

    static void POLYGLUE_CALL wake(void* data) {
        auto& signal = *static_cast<Signal*>(data);
        {
            const std::lock_guard lock(signal.mutex);
            signal.ready = true;
        }
        signal.changed.notify_one();
    }

    static void POLYGLUE_CALL keep(void*) {}

    static void testThreadsKeepOrderUnderBackpressure() {
        Stream stream(3);
        Signal producerSignal;
        Signal consumerSignal;
        constexpr std::uint64_t count = 1000;
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == POLYGLUE_OK);

        std::thread producer([&] {
            for (std::uint64_t value = 0; value < count; ++value) {
                auto next = item(value);

                while (polyglue_stream_offer(stream.producer, &next) == POLYGLUE_NOT_READY) {
                    polyglue_notification ready{&producerSignal, wake, keep};
                    CHECK(polyglue_stream_producer_watch(stream.producer, &ready) == POLYGLUE_OK);
                    producerSignal.wait();
                }
            }

            CHECK(polyglue_stream_end(stream.producer, POLYGLUE_OK) == POLYGLUE_OK);
        });

        std::uint64_t expected = 0;
        CHECK(polyglue_stream_request(stream.subscription, 7) == POLYGLUE_OK);

        for (;;) {
            polyglue_stream_event event{};
            const auto status = polyglue_stream_take(stream.subscription, &event);

            if (status == POLYGLUE_NOT_READY) {
                polyglue_notification ready{&consumerSignal, wake, keep};
                CHECK(polyglue_stream_watch(stream.subscription, &ready) == POLYGLUE_OK);
                consumerSignal.wait();
                continue;
            }

            CHECK(status == POLYGLUE_OK);

            if (event.kind == POLYGLUE_STREAM_END) {
                CHECK(event.status == POLYGLUE_OK);
                break;
            }

            CHECK(valueOf(event) == expected++);

            if (expected % 7 == 0) {
                CHECK(polyglue_stream_request(stream.subscription, 7) == POLYGLUE_OK);
            }
        }

        producer.join();
        CHECK(expected == count);
        stream.finish();
    }
};

}  // namespace polyglue::test

using polyglue::test::StreamEngineTest;

int main() {
    StreamEngineTest::testAnEmptyStreamCompletesBeforeItsFirstItem();
    StreamEngineTest::testDemandAndCapacityBoundALosslessProducer();
    StreamEngineTest::testFailureAndCancellationReleasePendingItems();
    StreamEngineTest::testReleasedTicketsAbandonCancelAndFailTheStream();
    StreamEngineTest::testThreadsKeepOrderUnderBackpressure();
}
