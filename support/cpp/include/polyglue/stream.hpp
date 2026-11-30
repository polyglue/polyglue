#ifndef POLYGLUE_STREAM_HPP
#define POLYGLUE_STREAM_HPP

#include <polyglue/stream.h>

#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <utility>

namespace polyglue {

namespace detail {

// A stream wakeup is shared between the waiter and the runtime notification, so a late wakeup never touches freed memory.
class StreamSignal {
   public:
    using Watch = polyglue_status (*)(polyglue_token, polyglue_notification*);

    static void wait(polyglue_token ticket, Watch watch) {
        auto signal = std::make_shared<StreamSignal>();
        auto owned = std::make_unique<std::shared_ptr<StreamSignal>>(signal);
        polyglue_notification notification{owned.get(), wake, destroy};
        const auto status = watch(ticket, &notification);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        (void)owned.release();
        std::unique_lock lock(signal->stored_mutex);
        signal->changed.wait(lock, [&signal] { return signal->stored_ready; });
    }

   private:
    static void POLYGLUE_CALL wake(void* data) noexcept {
        auto& signal = **static_cast<std::shared_ptr<StreamSignal>*>(data);

        {
            const std::lock_guard lock(signal.stored_mutex);
            signal.stored_ready = true;
        }

        signal.changed.notify_all();
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<std::shared_ptr<StreamSignal>> owned(static_cast<std::shared_ptr<StreamSignal>*>(data));
    }

    std::mutex stored_mutex;
    std::condition_variable changed;
    bool stored_ready = false;
};

}  // namespace detail

template <typename T, typename Traits>
class StreamSubscription {
   public:
    explicit StreamSubscription(polyglue_token subscription) noexcept : stored_subscription(subscription) {}
    StreamSubscription(StreamSubscription&& other) noexcept : stored_subscription(std::exchange(other.stored_subscription, {})) {}
    StreamSubscription& operator=(StreamSubscription&& other) noexcept {
        if (this != &other) {
            reset();
            stored_subscription = std::exchange(other.stored_subscription, {});
        }

        return *this;
    }
    ~StreamSubscription() { reset(); }

    void request(std::uint64_t count) {
        const auto status = polyglue_stream_request(stored_subscription, count);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    void cancel() {
        const auto status = polyglue_stream_cancel(stored_subscription);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status.
    std::optional<T> next() {
        for (;;) {
            typename Traits::Event event{};
            const auto status = Traits::take(stored_subscription, &event);

            if (status == POLYGLUE_NOT_READY) {
                detail::StreamSignal::wait(stored_subscription, polyglue_stream_watch);
                continue;
            }

            if (status != POLYGLUE_OK) {
                throw RuntimeError(status);
            }

            // An owned element stays in the event until it is copied, and the guard releases it on every path.
            const EventGuard guard{event};

            if (event.kind == POLYGLUE_STREAM_ITEM) {
                return Traits::value(event);
            }

            if (event.status != POLYGLUE_OK) {
                throw RuntimeError(event.status);
            }

            return std::nullopt;
        }
    }

   private:
    struct EventGuard {
        typename Traits::Event& event;

        ~EventGuard() { Traits::clear(event); }
    };

    void reset() noexcept {
        if (!polyglue_provider_is_empty(stored_subscription)) {
            (void)polyglue_stream_release(std::exchange(stored_subscription, {}));
        }
    }

    polyglue_token stored_subscription{};
};

template <typename T, typename Traits>
class StreamSource {
   public:
    using Value = T;
    using Codec = Traits;

    explicit StreamSource(polyglue_token source) noexcept : stored_source(source) {}
    StreamSource(StreamSource&& other) noexcept : stored_source(std::exchange(other.stored_source, {})) {}
    StreamSource& operator=(StreamSource&& other) noexcept {
        if (this != &other) {
            reset();
            stored_source = std::exchange(other.stored_source, {});
        }

        return *this;
    }
    ~StreamSource() { reset(); }

    static StreamSource adopt(polyglue_token* owner) noexcept { return StreamSource(std::exchange(*owner, {})); }

    [[nodiscard]] polyglue_token release() noexcept { return std::exchange(stored_source, {}); }

    StreamSubscription<T, Traits> subscribe() {
        polyglue_token subscription{};
        const auto status = polyglue_stream_subscribe(stored_source, &subscription);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        return StreamSubscription<T, Traits>(subscription);
    }

   private:
    void reset() noexcept {
        if (!polyglue_provider_is_empty(stored_source)) {
            (void)polyglue_stream_release(std::exchange(stored_source, {}));
        }
    }

    polyglue_token stored_source{};
};

template <typename T, typename Traits>
class StreamProducer {
   public:
    explicit StreamProducer(polyglue_token producer) noexcept : stored_producer(producer) {}
    StreamProducer(StreamProducer&& other) noexcept : stored_producer(std::exchange(other.stored_producer, {})) {}
    StreamProducer& operator=(StreamProducer&&) = delete;
    ~StreamProducer() {
        if (!polyglue_provider_is_empty(stored_producer)) {
            (void)polyglue_stream_release(stored_producer);
        }
    }

    polyglue_status offer(const T& value) { return Traits::offer(stored_producer, value); }

    // Waits for demand and capacity instead of dropping the item. Returns the status that ended the wait.
    polyglue_status send(const T& value) {
        for (;;) {
            const auto status = offer(value);

            if (status != POLYGLUE_NOT_READY) {
                return status;
            }

            detail::StreamSignal::wait(stored_producer, polyglue_stream_producer_watch);
        }
    }

    polyglue_status end(polyglue_status status = POLYGLUE_OK) noexcept { return polyglue_stream_end(stored_producer, status); }

   private:
    polyglue_token stored_producer{};
};

template <typename Source>
std::pair<StreamProducer<typename Source::Value, typename Source::Codec>, Source> make_stream(polyglue_token scope, std::uint32_t capacity = POLYGLUE_STREAM_DEFAULT_CAPACITY) {
    polyglue_token producer{};
    polyglue_token source{};
    const auto status = polyglue_stream_create(scope, capacity, &producer, &source);

    if (status != POLYGLUE_OK) {
        throw RuntimeError(status);
    }

    return {StreamProducer<typename Source::Value, typename Source::Codec>(producer), Source(source)};
}

}  // namespace polyglue

#endif
