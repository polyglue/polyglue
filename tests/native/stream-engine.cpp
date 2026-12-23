#include <polyglue/error-details.h>
#include <polyglue/stream.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

    static abi::AsyncPayload item(std::uint64_t value) {
        return {new std::uint64_t(value), destroyItem, sizeof(value)};
    }

    static std::uint64_t valueOf(const abi::StreamEvent& event) {
        const auto value = *static_cast<std::uint64_t*>(event.item.data);
        event.item.destroy(event.item.data);
        return value;
    }

    struct Stream {
        abi::Token context{};
        abi::Token producer{};
        abi::Token source{};
        abi::Token subscription{};

        explicit Stream(std::uint32_t capacity) {
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            CHECK(polyglue_stream_create(context, capacity, &producer, &source, nullptr) == Status::Ok);
        }

        void finish() {
            CHECK(polyglue_stream_release(producer, nullptr) == Status::Ok && polyglue_stream_release(source, nullptr) == Status::Ok);

            if (subscription.ticket != 0) {
                CHECK(polyglue_stream_release(subscription, nullptr) == Status::Ok);
            }

            CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
        }
    };

    static void testAnEmptyStreamCompletesBeforeItsFirstItem() {
        Stream stream(abi::streamDefaultCapacity);
        abi::Token second{};
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_subscribe(stream.source, &second, nullptr) == Status::InvalidState && second.ticket == 0);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::NotReady);
        CHECK(polyglue_stream_end(stream.producer, Status::Ok, nullptr) == Status::Ok && polyglue_stream_end(stream.producer, Status::Ok, nullptr) == Status::InvalidState);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::Ok);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::InvalidState);
        CHECK(polyglue_stream_request(stream.subscription, 1, nullptr) == Status::InvalidState);
        stream.finish();
    }

    static void testDemandAndCapacityBoundALosslessProducer() {
        Stream stream(2);
        auto first = item(1);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_offer(stream.producer, &first, nullptr) == Status::NotReady && first.data != nullptr);
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_offer(stream.producer, &first, nullptr) == Status::NotReady);
        CHECK(polyglue_stream_request(stream.subscription, 0, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_request(stream.subscription, 3, nullptr) == Status::Ok);
        CHECK(polyglue_stream_request(stream.subscription, UINT64_MAX, nullptr) == Status::InvalidArgument);

        abi::Notification consumer{&signals, signal, drop};
        CHECK(polyglue_stream_watch(stream.subscription, &consumer, nullptr) == Status::Ok && signals == 0);
        CHECK(polyglue_stream_offer(stream.producer, &first, nullptr) == Status::Ok && first.data == nullptr && signals == 1);
        auto second = item(2);
        auto third = item(3);
        CHECK(polyglue_stream_offer(stream.producer, &second, nullptr) == Status::Ok);
        CHECK(polyglue_stream_offer(stream.producer, &third, nullptr) == Status::NotReady);

        abi::Notification producer{&signals, signal, drop};
        CHECK(polyglue_stream_producer_watch(stream.producer, &producer, nullptr) == Status::Ok && signals == 1);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamItem && valueOf(event) == 1);
        CHECK(signals == 2 && dropped == 2);
        CHECK(polyglue_stream_offer(stream.producer, &third, nullptr) == Status::Ok);
        CHECK(polyglue_stream_end(stream.producer, Status::Ok, nullptr) == Status::Ok);
        auto late = item(4);
        CHECK(polyglue_stream_offer(stream.producer, &late, nullptr) == Status::InvalidState);
        late.destroy(late.data);

        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && valueOf(event) == 2);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && valueOf(event) == 3);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::Ok);
        stream.finish();
    }

    static void testFailureAndCancellationReleasePendingItems() {
        destroyed = 0;
        Stream failing(4);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(failing.source, &failing.subscription, nullptr) == Status::Ok && polyglue_stream_request(failing.subscription, 4, nullptr) == Status::Ok);

        for (std::uint64_t value = 0; value < 2; ++value) {
            auto next = item(value);
            CHECK(polyglue_stream_offer(failing.producer, &next, nullptr) == Status::Ok);
        }

        CHECK(polyglue_stream_end(failing.producer, Status::ProviderFailed, nullptr) == Status::Ok && destroyed == 2);
        CHECK(polyglue_stream_take(failing.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed);
        failing.finish();

        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription, nullptr) == Status::Ok && polyglue_stream_request(cancelled.subscription, 4, nullptr) == Status::Ok);
        auto queued = item(7);
        CHECK(polyglue_stream_offer(cancelled.producer, &queued, nullptr) == Status::Ok);
        abi::Notification consumer{&signals, signal, drop};
        const auto before = signals.load();
        CHECK(polyglue_stream_take(cancelled.subscription, &event, nullptr) == Status::Ok && valueOf(event) == 7);
        CHECK(polyglue_stream_watch(cancelled.subscription, &consumer, nullptr) == Status::Ok);
        auto pending = item(8);
        destroyed = 0;
        CHECK(polyglue_stream_cancel(cancelled.subscription, nullptr) == Status::Ok && polyglue_stream_cancel(cancelled.subscription, nullptr) == Status::InvalidState);
        CHECK(signals == before && polyglue_stream_offer(cancelled.producer, &pending, nullptr) == Status::Cancelled && pending.data != nullptr);
        pending.destroy(pending.data);
        CHECK(polyglue_stream_take(cancelled.subscription, &event, nullptr) == Status::Cancelled);
        CHECK(polyglue_stream_end(cancelled.producer, Status::Ok, nullptr) == Status::Cancelled);
        cancelled.finish();
    }

    static abi::ErrorDetails* details(Status code, const char* message) {
        const auto* text = reinterpret_cast<const std::uint8_t*>(message);
        abi::ErrorDetails* created = nullptr;
        CHECK(polyglue_error_details_create(code, {text, std::strlen(message)}, {text, 0}, {text, std::strlen(message)}, &created) == Status::Ok);
        return created;
    }

    // A failed end hands its details to the end event, rejects details that name no failure and releases them when the reader cancels first.
    static void testAFailedEndCarriesItsDetails() {
        Stream failing(4);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(failing.source, &failing.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_fail(failing.producer, nullptr, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::NotReady, "later"), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::ProviderFailed, "the sensor is gone"), nullptr) == Status::Ok);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::ProviderFailed, "again"), nullptr) == Status::InvalidState);
        CHECK(polyglue_stream_take(failing.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed && event.item.data != nullptr);
        const auto message = polyglue_error_details_message(static_cast<const abi::ErrorDetails*>(event.item.data));
        CHECK(message.size == 18 && std::memcmp(message.data, "the sensor is gone", 18) == 0);
        event.item.destroy(event.item.data);
        failing.finish();

        Stream plain(4);
        CHECK(polyglue_stream_subscribe(plain.source, &plain.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_end(plain.producer, Status::ProviderFailed, nullptr) == Status::Ok);
        CHECK(polyglue_stream_take(plain.subscription, &event, nullptr) == Status::Ok && event.status == Status::ProviderFailed && event.item.data == nullptr && event.item.destroy == nullptr);
        plain.finish();

        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_fail(cancelled.producer, details(Status::Cancelled, "stopped"), nullptr) == Status::Ok);
        CHECK(polyglue_stream_cancel(cancelled.subscription, nullptr) == Status::Ok);
        cancelled.finish();

        Stream unread(4);
        CHECK(polyglue_stream_fail(unread.producer, details(Status::InternalError, "never read"), nullptr) == Status::Ok);
        unread.finish();
    }

    static void testReleasedTicketsAbandonCancelAndFailTheStream() {
        Stream abandoned(4);
        auto offered = item(1);
        CHECK(polyglue_stream_release(abandoned.source, nullptr) == Status::Ok);
        CHECK(polyglue_stream_offer(abandoned.producer, &offered, nullptr) == Status::Cancelled);
        offered.destroy(offered.data);
        CHECK(polyglue_context_close(abandoned.context, nullptr) == Status::DrainPending);
        CHECK(polyglue_stream_release(abandoned.producer, nullptr) == Status::Ok && polyglue_stream_release(abandoned.producer, nullptr) == Status::StaleHandle);
        CHECK(polyglue_context_close(abandoned.context, nullptr) == Status::Ok && polyglue_context_release(abandoned.context, nullptr) == Status::Ok);

        Stream orphaned(4);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(orphaned.source, &orphaned.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_stream_release(orphaned.producer, nullptr) == Status::Ok);
        CHECK(polyglue_stream_take(orphaned.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed);
        CHECK(polyglue_stream_take(orphaned.producer, &event, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_stream_release(orphaned.source, nullptr) == Status::Ok && polyglue_stream_release(orphaned.subscription, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(orphaned.context, nullptr) == Status::Ok && polyglue_context_release(orphaned.context, nullptr) == Status::Ok);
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

    static void testAProducerLearnsThatItsReaderLeft() {
        signals = 0;
        dropped = 0;
        const auto notice = [] { return abi::Notification{&signals, signal, drop}; };

        // Outstanding demand hides a cancellation from the demand watch, so the cancellation has a watch of its own.
        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription, nullptr) == Status::Ok && polyglue_stream_request(cancelled.subscription, 1, nullptr) == Status::Ok);
        auto armed = notice();
        CHECK(polyglue_stream_producer_cancel_watch(cancelled.producer, &armed, nullptr) == Status::Ok && armed.notify == nullptr && signals == 0);
        auto second = notice();
        CHECK(polyglue_stream_producer_cancel_watch(cancelled.producer, &second, nullptr) == Status::InvalidState && second.notify != nullptr);
        CHECK(polyglue_stream_cancel(cancelled.subscription, nullptr) == Status::Ok && signals == 1 && dropped == 1);
        CHECK(polyglue_stream_producer_cancel_watch(cancelled.producer, &second, nullptr) == Status::Ok && signals == 2 && dropped == 2);
        cancelled.finish();

        Stream abandoned(4);
        auto unread = notice();
        CHECK(polyglue_stream_producer_cancel_watch(abandoned.producer, &unread, nullptr) == Status::Ok && signals == 2);
        CHECK(polyglue_stream_release(abandoned.source, nullptr) == Status::Ok && signals == 3 && dropped == 3);
        CHECK(polyglue_stream_release(abandoned.producer, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(abandoned.context, nullptr) == Status::Ok && polyglue_context_release(abandoned.context, nullptr) == Status::Ok);

        Stream ended(4);
        CHECK(polyglue_stream_subscribe(ended.source, &ended.subscription, nullptr) == Status::Ok);
        auto quiet = notice();
        CHECK(polyglue_stream_producer_cancel_watch(ended.producer, &quiet, nullptr) == Status::Ok);
        CHECK(polyglue_stream_end(ended.producer, Status::Ok, nullptr) == Status::Ok && signals == 3 && dropped == 4);
        auto late = notice();
        CHECK(polyglue_stream_producer_cancel_watch(ended.producer, &late, nullptr) == Status::InvalidState && signals == 3);
        ended.finish();
        CHECK(signals == 3 && dropped == 4);
    }

    // Nobody can continue the streams of a closed context, so its close wakes both sides once, releases the queued items and refuses the rest.
    static void testClosingTheContextWakesBothSides() {
        signals = 0;
        dropped = 0;
        destroyed = 0;
        const auto notice = [] { return abi::Notification{&signals, signal, drop}; };
        Stream waiting(1);
        CHECK(polyglue_stream_subscribe(waiting.source, &waiting.subscription, nullptr) == Status::Ok);
        auto demand = notice();
        auto cancellation = notice();
        auto items = notice();
        CHECK(polyglue_stream_producer_watch(waiting.producer, &demand, nullptr) == Status::Ok && polyglue_stream_producer_cancel_watch(waiting.producer, &cancellation, nullptr) == Status::Ok);
        CHECK(polyglue_stream_watch(waiting.subscription, &items, nullptr) == Status::Ok && signals == 0);
        CHECK(polyglue_context_close(waiting.context, nullptr) == Status::DrainPending && signals == 3 && dropped == 3);
        expectOver(waiting);

        destroyed = 0;
        Stream queued(1);
        CHECK(polyglue_stream_subscribe(queued.source, &queued.subscription, nullptr) == Status::Ok && polyglue_stream_request(queued.subscription, 1, nullptr) == Status::Ok);
        auto pending = item(5);
        CHECK(polyglue_stream_offer(queued.producer, &pending, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(queued.context, nullptr) == Status::DrainPending && destroyed == 1);
        expectOver(queued);
    }

    static void expectOver(Stream& stream) {
        abi::StreamEvent event{};
        auto refused = item(6);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Cancelled);
        CHECK(polyglue_stream_request(stream.subscription, 1, nullptr) == Status::InvalidState);
        CHECK(polyglue_stream_offer(stream.producer, &refused, nullptr) == Status::Cancelled);
        refused.destroy(refused.data);
        stream.finish();
    }

    // A stream that is over answers a watch at once, and an end drops the producer's own demand watch unrun.
    static void testAWatchOfAnEndedStreamRunsAtOnce() {
        signals = 0;
        dropped = 0;
        const auto notice = [] { return abi::Notification{&signals, signal, drop}; };
        abi::StreamEvent event{};
        Stream stream(1);
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription, nullptr) == Status::Ok);
        auto demand = notice();
        CHECK(polyglue_stream_producer_watch(stream.producer, &demand, nullptr) == Status::Ok);
        CHECK(polyglue_stream_end(stream.producer, Status::Ok, nullptr) == Status::Ok && signals == 0 && dropped == 1);
        CHECK(polyglue_stream_take(stream.subscription, &event, nullptr) == Status::Ok && event.kind == abi::streamEnd);

        auto lateReader = notice();
        auto lateProducer = notice();
        CHECK(polyglue_stream_watch(stream.subscription, &lateReader, nullptr) == Status::Ok && signals == 1 && dropped == 2);
        CHECK(polyglue_stream_producer_watch(stream.producer, &lateProducer, nullptr) == Status::Ok && signals == 2 && dropped == 3);
        stream.finish();
    }

    static void testThreadsKeepOrderUnderBackpressure() {
        Stream stream(3);
        Signal producerSignal;
        Signal consumerSignal;
        constexpr std::uint64_t count = 1000;
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription, nullptr) == Status::Ok);

        std::thread producer([&] {
            for (std::uint64_t value = 0; value < count; ++value) {
                auto next = item(value);

                while (polyglue_stream_offer(stream.producer, &next, nullptr) == Status::NotReady) {
                    abi::Notification ready{&producerSignal, wake, keep};
                    CHECK(polyglue_stream_producer_watch(stream.producer, &ready, nullptr) == Status::Ok);
                    producerSignal.wait();
                }
            }

            CHECK(polyglue_stream_end(stream.producer, Status::Ok, nullptr) == Status::Ok);
        });

        std::uint64_t expected = 0;
        CHECK(polyglue_stream_request(stream.subscription, 7, nullptr) == Status::Ok);

        for (;;) {
            abi::StreamEvent event{};
            const auto status = polyglue_stream_take(stream.subscription, &event, nullptr);

            if (status == Status::NotReady) {
                abi::Notification ready{&consumerSignal, wake, keep};
                CHECK(polyglue_stream_watch(stream.subscription, &ready, nullptr) == Status::Ok);
                consumerSignal.wait();
                continue;
            }

            CHECK(status == Status::Ok);

            if (event.kind == abi::streamEnd) {
                CHECK(event.status == Status::Ok);
                break;
            }

            CHECK(valueOf(event) == expected++);

            if (expected % 7 == 0) {
                CHECK(polyglue_stream_request(stream.subscription, 7, nullptr) == Status::Ok);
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
    StreamEngineTest::testAFailedEndCarriesItsDetails();
    StreamEngineTest::testReleasedTicketsAbandonCancelAndFailTheStream();
    StreamEngineTest::testAProducerLearnsThatItsReaderLeft();
    StreamEngineTest::testClosingTheContextWakesBothSides();
    StreamEngineTest::testAWatchOfAnEndedStreamRunsAtOnce();
    StreamEngineTest::testThreadsKeepOrderUnderBackpressure();
}
