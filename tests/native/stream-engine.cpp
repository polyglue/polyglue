#include <polyglue/stream.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace {

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

std::atomic<int> destroyed{0};
std::atomic<int> signals{0};
std::atomic<int> dropped{0};

void PG_CALL destroy_item(void* data) {
    delete static_cast<std::uint64_t*>(data);
    ++destroyed;
}

void PG_CALL signal(void*) {
    ++signals;
}

void PG_CALL drop(void*) {
    ++dropped;
}

pg_async_payload item(std::uint64_t value) {
    return {new std::uint64_t(value), destroy_item};
}

std::uint64_t value_of(const pg_stream_event& event) {
    const auto value = *static_cast<std::uint64_t*>(event.item.data);
    event.item.destroy(event.item.data);
    return value;
}

struct Stream {
    pg_token context{};
    pg_token producer{};
    pg_token source{};
    pg_token subscription{};

    explicit Stream(std::uint32_t capacity) {
        CHECK(pg_context_open(&context) == PG_OK);
        CHECK(pg_stream_create(context, capacity, &producer, &source) == PG_OK);
    }

    void finish() {
        CHECK(pg_stream_release(producer) == PG_OK && pg_stream_release(source) == PG_OK);

        if (subscription.ticket != 0) {
            CHECK(pg_stream_release(subscription) == PG_OK);
        }

        CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    }
};

void test_an_empty_stream_completes_before_its_first_item() {
    Stream stream(PG_STREAM_DEFAULT_CAPACITY);
    pg_token second{};
    pg_stream_event event{};
    CHECK(pg_stream_subscribe(stream.source, &stream.subscription) == PG_OK);
    CHECK(pg_stream_subscribe(stream.source, &second) == PG_INVALID_STATE && second.ticket == 0);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_NOT_READY);
    CHECK(pg_stream_end(stream.producer, PG_OK) == PG_OK && pg_stream_end(stream.producer, PG_OK) == PG_INVALID_STATE);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_OK);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_INVALID_STATE);
    CHECK(pg_stream_request(stream.subscription, 1) == PG_INVALID_STATE);
    stream.finish();
}

void test_demand_and_capacity_bound_a_lossless_producer() {
    Stream stream(2);
    auto first = item(1);
    pg_stream_event event{};
    CHECK(pg_stream_offer(stream.producer, &first) == PG_NOT_READY && first.data != nullptr);
    CHECK(pg_stream_subscribe(stream.source, &stream.subscription) == PG_OK);
    CHECK(pg_stream_offer(stream.producer, &first) == PG_NOT_READY);
    CHECK(pg_stream_request(stream.subscription, 0) == PG_INVALID_ARGUMENT);
    CHECK(pg_stream_request(stream.subscription, 3) == PG_OK);
    CHECK(pg_stream_request(stream.subscription, UINT64_MAX) == PG_INVALID_ARGUMENT);

    pg_notification consumer{&signals, signal, drop};
    CHECK(pg_stream_watch(stream.subscription, &consumer) == PG_OK && signals == 0);
    CHECK(pg_stream_offer(stream.producer, &first) == PG_OK && first.data == nullptr && signals == 1);
    auto second = item(2);
    auto third = item(3);
    CHECK(pg_stream_offer(stream.producer, &second) == PG_OK);
    CHECK(pg_stream_offer(stream.producer, &third) == PG_NOT_READY);

    pg_notification producer{&signals, signal, drop};
    CHECK(pg_stream_producer_watch(stream.producer, &producer) == PG_OK && signals == 1);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_OK && event.kind == PG_STREAM_ITEM && value_of(event) == 1);
    CHECK(signals == 2 && dropped == 2);
    CHECK(pg_stream_offer(stream.producer, &third) == PG_OK);
    CHECK(pg_stream_end(stream.producer, PG_OK) == PG_OK);
    auto late = item(4);
    CHECK(pg_stream_offer(stream.producer, &late) == PG_INVALID_STATE);
    late.destroy(late.data);

    CHECK(pg_stream_take(stream.subscription, &event) == PG_OK && value_of(event) == 2);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_OK && value_of(event) == 3);
    CHECK(pg_stream_take(stream.subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_OK);
    stream.finish();
}

void test_failure_and_cancellation_release_pending_items() {
    destroyed = 0;
    Stream failing(4);
    pg_stream_event event{};
    CHECK(pg_stream_subscribe(failing.source, &failing.subscription) == PG_OK && pg_stream_request(failing.subscription, 4) == PG_OK);

    for (std::uint64_t value = 0; value < 2; ++value) {
        auto next = item(value);
        CHECK(pg_stream_offer(failing.producer, &next) == PG_OK);
    }

    CHECK(pg_stream_end(failing.producer, PG_PROVIDER_FAILED) == PG_OK && destroyed == 2);
    CHECK(pg_stream_take(failing.subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_PROVIDER_FAILED);
    failing.finish();

    Stream cancelled(4);
    CHECK(pg_stream_subscribe(cancelled.source, &cancelled.subscription) == PG_OK && pg_stream_request(cancelled.subscription, 4) == PG_OK);
    auto queued = item(7);
    CHECK(pg_stream_offer(cancelled.producer, &queued) == PG_OK);
    pg_notification consumer{&signals, signal, drop};
    const auto before = signals.load();
    CHECK(pg_stream_take(cancelled.subscription, &event) == PG_OK && value_of(event) == 7);
    CHECK(pg_stream_watch(cancelled.subscription, &consumer) == PG_OK);
    auto pending = item(8);
    destroyed = 0;
    CHECK(pg_stream_cancel(cancelled.subscription) == PG_OK && pg_stream_cancel(cancelled.subscription) == PG_INVALID_STATE);
    CHECK(signals == before && pg_stream_offer(cancelled.producer, &pending) == PG_CANCELLED && pending.data != nullptr);
    pending.destroy(pending.data);
    CHECK(pg_stream_take(cancelled.subscription, &event) == PG_CANCELLED);
    CHECK(pg_stream_end(cancelled.producer, PG_OK) == PG_CANCELLED);
    cancelled.finish();
}

void test_released_tickets_abandon_cancel_and_fail_the_stream() {
    Stream abandoned(4);
    auto offered = item(1);
    CHECK(pg_stream_release(abandoned.source) == PG_OK);
    CHECK(pg_stream_offer(abandoned.producer, &offered) == PG_CANCELLED);
    offered.destroy(offered.data);
    CHECK(pg_context_close(abandoned.context) == PG_DRAIN_PENDING);
    CHECK(pg_stream_release(abandoned.producer) == PG_OK && pg_stream_release(abandoned.producer) == PG_STALE_HANDLE);
    CHECK(pg_context_close(abandoned.context) == PG_OK && pg_context_release(abandoned.context) == PG_OK);

    Stream orphaned(4);
    pg_stream_event event{};
    CHECK(pg_stream_subscribe(orphaned.source, &orphaned.subscription) == PG_OK);
    CHECK(pg_stream_release(orphaned.producer) == PG_OK);
    CHECK(pg_stream_take(orphaned.subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_PROVIDER_FAILED);
    CHECK(pg_stream_take(orphaned.producer, &event) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_stream_release(orphaned.source) == PG_OK && pg_stream_release(orphaned.subscription) == PG_OK);
    CHECK(pg_context_close(orphaned.context) == PG_OK && pg_context_release(orphaned.context) == PG_OK);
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

void PG_CALL wake(void* data) {
    auto& signal = *static_cast<Signal*>(data);
    {
        const std::lock_guard lock(signal.mutex);
        signal.ready = true;
    }
    signal.changed.notify_one();
}

void PG_CALL keep(void*) {}

void test_threads_keep_order_under_backpressure() {
    Stream stream(3);
    Signal producer_signal;
    Signal consumer_signal;
    constexpr std::uint64_t count = 1000;
    CHECK(pg_stream_subscribe(stream.source, &stream.subscription) == PG_OK);

    std::thread producer([&] {
        for (std::uint64_t value = 0; value < count; ++value) {
            auto next = item(value);

            while (pg_stream_offer(stream.producer, &next) == PG_NOT_READY) {
                pg_notification ready{&producer_signal, wake, keep};
                CHECK(pg_stream_producer_watch(stream.producer, &ready) == PG_OK);
                producer_signal.wait();
            }
        }

        CHECK(pg_stream_end(stream.producer, PG_OK) == PG_OK);
    });

    std::uint64_t expected = 0;
    CHECK(pg_stream_request(stream.subscription, 7) == PG_OK);

    for (;;) {
        pg_stream_event event{};
        const auto status = pg_stream_take(stream.subscription, &event);

        if (status == PG_NOT_READY) {
            pg_notification ready{&consumer_signal, wake, keep};
            CHECK(pg_stream_watch(stream.subscription, &ready) == PG_OK);
            consumer_signal.wait();
            continue;
        }

        CHECK(status == PG_OK);

        if (event.kind == PG_STREAM_END) {
            CHECK(event.status == PG_OK);
            break;
        }

        CHECK(value_of(event) == expected++);

        if (expected % 7 == 0) {
            CHECK(pg_stream_request(stream.subscription, 7) == PG_OK);
        }
    }

    producer.join();
    CHECK(expected == count);
    stream.finish();
}

}  // namespace

int main() {
    test_an_empty_stream_completes_before_its_first_item();
    test_demand_and_capacity_bound_a_lossless_producer();
    test_failure_and_cancellation_release_pending_items();
    test_released_tickets_abandon_cancel_and_fail_the_stream();
    test_threads_keep_order_under_backpressure();
}
