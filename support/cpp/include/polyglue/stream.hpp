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
        std::unique_lock lock(signal->mutex_);
        signal->changed_.wait(lock, [&signal] { return signal->ready_; });
    }

   private:
    static void POLYGLUE_CALL wake(void* data) noexcept {
        auto& signal = **static_cast<std::shared_ptr<StreamSignal>*>(data);

        {
            const std::lock_guard lock(signal.mutex_);
            signal.ready_ = true;
        }

        signal.changed_.notify_all();
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<std::shared_ptr<StreamSignal>> owned(static_cast<std::shared_ptr<StreamSignal>*>(data));
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    bool ready_ = false;
};

}  // namespace detail

template <typename T, typename Traits>
class StreamSubscription {
   public:
    explicit StreamSubscription(polyglue_token subscription) noexcept : subscription_(subscription) {}
    StreamSubscription(StreamSubscription&& other) noexcept : subscription_(std::exchange(other.subscription_, {})) {}
    StreamSubscription& operator=(StreamSubscription&& other) noexcept {
        if (this != &other) {
            reset();
            subscription_ = std::exchange(other.subscription_, {});
        }

        return *this;
    }
    ~StreamSubscription() { reset(); }

    void request(std::uint64_t count) {
        const auto status = polyglue_stream_request(subscription_, count);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    void cancel() {
        const auto status = polyglue_stream_cancel(subscription_);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status.
    std::optional<T> next() {
        for (;;) {
            typename Traits::Event event{};
            const auto status = Traits::take(subscription_, &event);

            if (status == POLYGLUE_NOT_READY) {
                detail::StreamSignal::wait(subscription_, polyglue_stream_watch);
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
        if (!polyglue_provider_is_empty(subscription_)) {
            (void)polyglue_stream_release(std::exchange(subscription_, {}));
        }
    }

    polyglue_token subscription_{};
};

template <typename T, typename Traits>
class StreamSource {
   public:
    using Value = T;
    using Codec = Traits;

    explicit StreamSource(polyglue_token source) noexcept : source_(source) {}
    StreamSource(StreamSource&& other) noexcept : source_(std::exchange(other.source_, {})) {}
    StreamSource& operator=(StreamSource&& other) noexcept {
        if (this != &other) {
            reset();
            source_ = std::exchange(other.source_, {});
        }

        return *this;
    }
    ~StreamSource() { reset(); }

    static StreamSource adopt(polyglue_token* owner) noexcept { return StreamSource(std::exchange(*owner, {})); }

    [[nodiscard]] polyglue_token release() noexcept { return std::exchange(source_, {}); }

    StreamSubscription<T, Traits> subscribe() {
        polyglue_token subscription{};
        const auto status = polyglue_stream_subscribe(source_, &subscription);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        return StreamSubscription<T, Traits>(subscription);
    }

   private:
    void reset() noexcept {
        if (!polyglue_provider_is_empty(source_)) {
            (void)polyglue_stream_release(std::exchange(source_, {}));
        }
    }

    polyglue_token source_{};
};

template <typename T, typename Traits>
class StreamProducer {
   public:
    explicit StreamProducer(polyglue_token producer) noexcept : producer_(producer) {}
    StreamProducer(StreamProducer&& other) noexcept : producer_(std::exchange(other.producer_, {})) {}
    StreamProducer& operator=(StreamProducer&&) = delete;
    ~StreamProducer() {
        if (!polyglue_provider_is_empty(producer_)) {
            (void)polyglue_stream_release(producer_);
        }
    }

    polyglue_status offer(const T& value) { return Traits::offer(producer_, value); }

    // Waits for demand and capacity instead of dropping the item. Returns the status that ended the wait.
    polyglue_status send(const T& value) {
        for (;;) {
            const auto status = offer(value);

            if (status != POLYGLUE_NOT_READY) {
                return status;
            }

            detail::StreamSignal::wait(producer_, polyglue_stream_producer_watch);
        }
    }

    polyglue_status end(polyglue_status status = POLYGLUE_OK) noexcept { return polyglue_stream_end(producer_, status); }

   private:
    polyglue_token producer_{};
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
