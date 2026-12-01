#ifndef POLYGLUE_STREAM_SUBSCRIPTION_HPP
#define POLYGLUE_STREAM_SUBSCRIPTION_HPP

#include <polyglue/stream.h>
#include <polyglue/status-code.hpp>

#include <cstdint>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/stream-signal.hpp>
#include <utility>

namespace polyglue {

template <typename T, typename Traits>
class StreamSource;

template <typename T, typename Traits>
class StreamSubscription {
   public:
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
        const auto status = StatusCode::from(polyglue_stream_request(storedSubscription, count));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    void cancel() {
        const auto status = StatusCode::from(polyglue_stream_cancel(storedSubscription));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status.
    std::optional<T> next() {
        for (;;) {
            typename Traits::Event event{};
            const auto status = StatusCode::from(Traits::take(storedSubscription, &event));

            if (status == Status::NotReady) {
                detail::StreamSignal::wait(storedSubscription, polyglue_stream_watch);
                continue;
            }

            if (status != Status::Ok) {
                throw RuntimeError(status);
            }

            // An owned element stays in the event until it is copied, and the guard releases it on every path.
            const EventGuard guard{event};

            if (event.kind == POLYGLUE_STREAM_ITEM) {
                return Traits::value(event);
            }

            if (StatusCode::from(event.status) != Status::Ok) {
                throw RuntimeError(StatusCode::from(event.status));
            }

            return std::nullopt;
        }
    }

   private:
    friend class StreamSource<T, Traits>;

    struct EventGuard {
        typename Traits::Event& event;

        ~EventGuard() { Traits::clear(event); }
    };

    explicit StreamSubscription(polyglue_token subscription) noexcept : storedSubscription(subscription) {}

    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSubscription)) {
            (void)StatusCode::from(polyglue_stream_release(std::exchange(storedSubscription, {})));
        }
    }

    polyglue_token storedSubscription{};
};

}  // namespace polyglue

#endif
