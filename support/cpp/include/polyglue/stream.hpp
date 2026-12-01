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
            throw RuntimeError(StatusCode::from(status));
        }

        (void)owned.release();
        std::unique_lock lock(signal->storedMutex);
        signal->changed.wait(lock, [&signal] { return signal->storedReady; });
    }

   private:
    static void POLYGLUE_CALL wake(void* data) noexcept {
        auto& signal = **static_cast<std::shared_ptr<StreamSignal>*>(data);

        {
            const std::lock_guard lock(signal.storedMutex);
            signal.storedReady = true;
        }

        signal.changed.notify_all();
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<std::shared_ptr<StreamSignal>> owned(static_cast<std::shared_ptr<StreamSignal>*>(data));
    }

    std::mutex storedMutex;
    std::condition_variable changed;
    bool storedReady = false;
};

}  // namespace detail

template <typename T, typename Traits>
class StreamSubscription {
   public:
    explicit StreamSubscription(polyglue_token subscription) noexcept : storedSubscription(subscription) {}
    StreamSubscription(StreamSubscription&& other) noexcept : storedSubscription(std::exchange(other.storedSubscription, {})) {}
    StreamSubscription& operator=(StreamSubscription&& other) noexcept {
        if (this != &other) {
            reset();
            storedSubscription = std::exchange(other.storedSubscription, {});
        }

        return *this;
    }
    ~StreamSubscription() { reset(); }

    void request(std::uint64_t count) {
        const auto status = polyglue_stream_request(storedSubscription, count);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }

    void cancel() {
        const auto status = polyglue_stream_cancel(storedSubscription);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status.
    std::optional<T> next() {
        for (;;) {
            typename Traits::Event event{};
            const auto status = Traits::take(storedSubscription, &event);

            if (status == POLYGLUE_NOT_READY) {
                detail::StreamSignal::wait(storedSubscription, polyglue_stream_watch);
                continue;
            }

            if (status != POLYGLUE_OK) {
                throw RuntimeError(StatusCode::from(status));
            }

            // An owned element stays in the event until it is copied, and the guard releases it on every path.
            const EventGuard guard{event};

            if (event.kind == POLYGLUE_STREAM_ITEM) {
                return Traits::value(event);
            }

            if (event.status != POLYGLUE_OK) {
                throw RuntimeError(StatusCode::from(event.status));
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
        if (!polyglue_provider_is_empty(storedSubscription)) {
            (void)polyglue_stream_release(std::exchange(storedSubscription, {}));
        }
    }

    polyglue_token storedSubscription{};
};

template <typename T, typename Traits>
class StreamProducer;

template <typename T, typename Traits>
class StreamSource {
   public:
    using Value = T;
    using Codec = Traits;

    explicit StreamSource(polyglue_token source) noexcept : storedSource(source) {}
    StreamSource(StreamSource&& other) noexcept : storedSource(std::exchange(other.storedSource, {})) {}
    StreamSource& operator=(StreamSource&& other) noexcept {
        if (this != &other) {
            reset();
            storedSource = std::exchange(other.storedSource, {});
        }

        return *this;
    }
    ~StreamSource() { reset(); }

    static StreamSource adopt(polyglue_token* owner) noexcept { return StreamSource(std::exchange(*owner, {})); }

    static std::pair<StreamProducer<T, Traits>, StreamSource> create(polyglue_token scope, std::uint32_t capacity = POLYGLUE_STREAM_DEFAULT_CAPACITY);

    [[nodiscard]] polyglue_token release() noexcept { return std::exchange(storedSource, {}); }

    StreamSubscription<T, Traits> subscribe() {
        polyglue_token subscription{};
        const auto status = polyglue_stream_subscribe(storedSource, &subscription);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }

        return StreamSubscription<T, Traits>(subscription);
    }

   private:
    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSource)) {
            (void)polyglue_stream_release(std::exchange(storedSource, {}));
        }
    }

    polyglue_token storedSource{};
};

template <typename T, typename Traits>
class StreamProducer {
   public:
    explicit StreamProducer(polyglue_token producer) noexcept : storedProducer(producer) {}
    StreamProducer(StreamProducer&& other) noexcept : storedProducer(std::exchange(other.storedProducer, {})) {}
    StreamProducer& operator=(StreamProducer&&) = delete;
    ~StreamProducer() {
        if (!polyglue_provider_is_empty(storedProducer)) {
            (void)polyglue_stream_release(storedProducer);
        }
    }

    Status offer(const T& value) { return StatusCode::from(Traits::offer(storedProducer, value)); }

    // Waits for demand and capacity instead of dropping the item. Returns the status that ended the wait.
    Status send(const T& value) {
        for (;;) {
            const auto status = offer(value);

            if (status != Status::NotReady) {
                return status;
            }

            detail::StreamSignal::wait(storedProducer, polyglue_stream_producer_watch);
        }
    }

    Status end(Status status = Status::Ok) noexcept { return StatusCode::from(polyglue_stream_end(storedProducer, StatusCode::code(status))); }

   private:
    polyglue_token storedProducer{};
};

template <typename T, typename Traits>
std::pair<StreamProducer<T, Traits>, StreamSource<T, Traits>> StreamSource<T, Traits>::create(polyglue_token scope, std::uint32_t capacity) {
    polyglue_token producer{};
    polyglue_token source{};
    const auto status = polyglue_stream_create(scope, capacity, &producer, &source);

    if (status != POLYGLUE_OK) {
        throw RuntimeError(StatusCode::from(status));
    }

    return {StreamProducer<T, Traits>(producer), StreamSource(source)};
}

}  // namespace polyglue

#endif
