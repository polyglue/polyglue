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
        return {new std::uint64_t(value), destroyItem};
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
            CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
            CHECK(polyglue_stream_create(context, capacity, &producer, &source) == Status::Ok);
        }

        void finish() {
            CHECK(polyglue_stream_release(producer) == Status::Ok && polyglue_stream_release(source) == Status::Ok);

            if (subscription.ticket != 0) {
                CHECK(polyglue_stream_release(subscription) == Status::Ok);
            }

            CHECK(polyglue_context_close(context) == Status::Ok && polyglue_context_release(context) == Status::Ok);
        }
    };

    static void testAnEmptyStreamCompletesBeforeItsFirstItem() {
        Stream stream(abi::streamDefaultCapacity);
        abi::Token second{};
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == Status::Ok);
        CHECK(polyglue_stream_subscribe(stream.source, &second) == Status::InvalidState && second.ticket == 0);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::NotReady);
        CHECK(polyglue_stream_end(stream.producer, Status::Ok) == Status::Ok && polyglue_stream_end(stream.producer, Status::Ok) == Status::InvalidState);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::Ok);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::InvalidState);
        CHECK(polyglue_stream_request(stream.subscription, 1) == Status::InvalidState);
        stream.finish();
    }

    static void testDemandAndCapacityBoundALosslessProducer() {
        Stream stream(2);
        auto first = item(1);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_offer(stream.producer, &first) == Status::NotReady && first.data != nullptr);
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == Status::Ok);
        CHECK(polyglue_stream_offer(stream.producer, &first) == Status::NotReady);
        CHECK(polyglue_stream_request(stream.subscription, 0) == Status::InvalidArgument);
        CHECK(polyglue_stream_request(stream.subscription, 3) == Status::Ok);
        CHECK(polyglue_stream_request(stream.subscription, UINT64_MAX) == Status::InvalidArgument);

        abi::Notification consumer{&signals, signal, drop};
        CHECK(polyglue_stream_watch(stream.subscription, &consumer) == Status::Ok && signals == 0);
        CHECK(polyglue_stream_offer(stream.producer, &first) == Status::Ok && first.data == nullptr && signals == 1);
        auto second = item(2);
        auto third = item(3);
        CHECK(polyglue_stream_offer(stream.producer, &second) == Status::Ok);
        CHECK(polyglue_stream_offer(stream.producer, &third) == Status::NotReady);

        abi::Notification producer{&signals, signal, drop};
        CHECK(polyglue_stream_producer_watch(stream.producer, &producer) == Status::Ok && signals == 1);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::Ok && event.kind == abi::streamItem && valueOf(event) == 1);
        CHECK(signals == 2 && dropped == 2);
        CHECK(polyglue_stream_offer(stream.producer, &third) == Status::Ok);
        CHECK(polyglue_stream_end(stream.producer, Status::Ok) == Status::Ok);
        auto late = item(4);
        CHECK(polyglue_stream_offer(stream.producer, &late) == Status::InvalidState);
        late.destroy(late.data);

        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::Ok && valueOf(event) == 2);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::Ok && valueOf(event) == 3);
        CHECK(polyglue_stream_take(stream.subscription, &event) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::Ok);
        stream.finish();
    }

    static void testFailureAndCancellationReleasePendingItems() {
        destroyed = 0;
        Stream failing(4);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(failing.source, &failing.subscription) == Status::Ok && polyglue_stream_request(failing.subscription, 4) == Status::Ok);

        for (std::uint64_t value = 0; value < 2; ++value) {
            auto next = item(value);
            CHECK(polyglue_stream_offer(failing.producer, &next) == Status::Ok);
        }

        CHECK(polyglue_stream_end(failing.producer, Status::ProviderFailed) == Status::Ok && destroyed == 2);
        CHECK(polyglue_stream_take(failing.subscription, &event) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed);
        failing.finish();

        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription) == Status::Ok && polyglue_stream_request(cancelled.subscription, 4) == Status::Ok);
        auto queued = item(7);
        CHECK(polyglue_stream_offer(cancelled.producer, &queued) == Status::Ok);
        abi::Notification consumer{&signals, signal, drop};
        const auto before = signals.load();
        CHECK(polyglue_stream_take(cancelled.subscription, &event) == Status::Ok && valueOf(event) == 7);
        CHECK(polyglue_stream_watch(cancelled.subscription, &consumer) == Status::Ok);
        auto pending = item(8);
        destroyed = 0;
        CHECK(polyglue_stream_cancel(cancelled.subscription) == Status::Ok && polyglue_stream_cancel(cancelled.subscription) == Status::InvalidState);
        CHECK(signals == before && polyglue_stream_offer(cancelled.producer, &pending) == Status::Cancelled && pending.data != nullptr);
        pending.destroy(pending.data);
        CHECK(polyglue_stream_take(cancelled.subscription, &event) == Status::Cancelled);
        CHECK(polyglue_stream_end(cancelled.producer, Status::Ok) == Status::Cancelled);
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
        CHECK(polyglue_stream_subscribe(failing.source, &failing.subscription) == Status::Ok);
        CHECK(polyglue_stream_fail(failing.producer, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::NotReady, "later")) == Status::InvalidArgument);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::ProviderFailed, "the sensor is gone")) == Status::Ok);
        CHECK(polyglue_stream_fail(failing.producer, details(Status::ProviderFailed, "again")) == Status::InvalidState);
        CHECK(polyglue_stream_take(failing.subscription, &event) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed && event.item.data != nullptr);
        const auto message = polyglue_error_details_message(static_cast<const abi::ErrorDetails*>(event.item.data));
        CHECK(message.size == 18 && std::memcmp(message.data, "the sensor is gone", 18) == 0);
        event.item.destroy(event.item.data);
        failing.finish();

        Stream plain(4);
        CHECK(polyglue_stream_subscribe(plain.source, &plain.subscription) == Status::Ok);
        CHECK(polyglue_stream_end(plain.producer, Status::ProviderFailed) == Status::Ok);
        CHECK(polyglue_stream_take(plain.subscription, &event) == Status::Ok && event.status == Status::ProviderFailed && event.item.data == nullptr && event.item.destroy == nullptr);
        plain.finish();

        Stream cancelled(4);
        CHECK(polyglue_stream_subscribe(cancelled.source, &cancelled.subscription) == Status::Ok);
        CHECK(polyglue_stream_fail(cancelled.producer, details(Status::Cancelled, "stopped")) == Status::Ok);
        CHECK(polyglue_stream_cancel(cancelled.subscription) == Status::Ok);
        cancelled.finish();

        Stream unread(4);
        CHECK(polyglue_stream_fail(unread.producer, details(Status::InternalError, "never read")) == Status::Ok);
        unread.finish();
    }

    static void testReleasedTicketsAbandonCancelAndFailTheStream() {
        Stream abandoned(4);
        auto offered = item(1);
        CHECK(polyglue_stream_release(abandoned.source) == Status::Ok);
        CHECK(polyglue_stream_offer(abandoned.producer, &offered) == Status::Cancelled);
        offered.destroy(offered.data);
        CHECK(polyglue_context_close(abandoned.context) == Status::DrainPending);
        CHECK(polyglue_stream_release(abandoned.producer) == Status::Ok && polyglue_stream_release(abandoned.producer) == Status::StaleHandle);
        CHECK(polyglue_context_close(abandoned.context) == Status::Ok && polyglue_context_release(abandoned.context) == Status::Ok);

        Stream orphaned(4);
        abi::StreamEvent event{};
        CHECK(polyglue_stream_subscribe(orphaned.source, &orphaned.subscription) == Status::Ok);
        CHECK(polyglue_stream_release(orphaned.producer) == Status::Ok);
        CHECK(polyglue_stream_take(orphaned.subscription, &event) == Status::Ok && event.kind == abi::streamEnd && event.status == Status::ProviderFailed);
        CHECK(polyglue_stream_take(orphaned.producer, &event) == Status::WrongHandleKind);
        CHECK(polyglue_stream_release(orphaned.source) == Status::Ok && polyglue_stream_release(orphaned.subscription) == Status::Ok);
        CHECK(polyglue_context_close(orphaned.context) == Status::Ok && polyglue_context_release(orphaned.context) == Status::Ok);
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
        CHECK(polyglue_stream_subscribe(stream.source, &stream.subscription) == Status::Ok);

        std::thread producer([&] {
            for (std::uint64_t value = 0; value < count; ++value) {
                auto next = item(value);

                while (polyglue_stream_offer(stream.producer, &next) == Status::NotReady) {
                    abi::Notification ready{&producerSignal, wake, keep};
                    CHECK(polyglue_stream_producer_watch(stream.producer, &ready) == Status::Ok);
                    producerSignal.wait();
                }
            }

            CHECK(polyglue_stream_end(stream.producer, Status::Ok) == Status::Ok);
        });

        std::uint64_t expected = 0;
        CHECK(polyglue_stream_request(stream.subscription, 7) == Status::Ok);

        for (;;) {
            abi::StreamEvent event{};
            const auto status = polyglue_stream_take(stream.subscription, &event);

            if (status == Status::NotReady) {
                abi::Notification ready{&consumerSignal, wake, keep};
                CHECK(polyglue_stream_watch(stream.subscription, &ready) == Status::Ok);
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
                CHECK(polyglue_stream_request(stream.subscription, 7) == Status::Ok);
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
    StreamEngineTest::testThreadsKeepOrderUnderBackpressure();
}
