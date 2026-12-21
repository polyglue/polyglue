#ifndef POLYGLUE_STREAM_SUBSCRIPTION_HPP
#define POLYGLUE_STREAM_SUBSCRIPTION_HPP

#include <polyglue/stream.h>

#include <cstdint>
#include <optional>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-signal.hpp>
#include <utility>

namespace polyglue {

template <typename T, typename Traits>
class StreamSource;

template <typename T, typename Traits>
class StreamSubscription {
   public:
    StreamSubscription(StreamSubscription&& other) noexcept : storedSubscription(std::exchange(other.storedSubscription, {})), outstandingDemand(std::exchange(other.outstandingDemand, 0)) {}

    StreamSubscription& operator=(StreamSubscription&& other) noexcept {
        if (this != &other) {
            reset();
            storedSubscription = std::exchange(other.storedSubscription, {});
            outstandingDemand = std::exchange(other.outstandingDemand, 0);
        }

        return *this;
    }

    ~StreamSubscription() { reset(); }

    void request(std::uint64_t count) {
        const auto status = static_cast<Status>(polyglue_stream_request(storedSubscription, count));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        // The core rejects a request that would overflow its demand, so this sum stays in range.
        outstandingDemand += count;
    }

    void cancel() {
        const auto status = static_cast<Status>(polyglue_stream_cancel(storedSubscription));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status. It requests one item itself when no earlier request is outstanding, so a reader never waits for an item nobody asked for.
    std::optional<T> next() {
        if (outstandingDemand == 0) {
            request(1);
        }

        for (;;) {
            typename Traits::Event event{};
            const auto status = Traits::take(storedSubscription, &event);

            if (status == Status::NotReady) {
                detail::StreamSignal::wait(storedSubscription, polyglue_stream_watch);
                continue;
            }

            if (status != Status::Ok) {
                throw RuntimeError(status);
            }

            // An owned element stays in the event until it is copied, and the guard releases it on every path.
            const EventGuard guard{event};

            if (event.kind == abi::streamItem) {
                if (outstandingDemand != 0) {
                    --outstandingDemand;
                }

                return Traits::value(event);
            }

            if (event.status != Status::Ok) {
                throw RuntimeError(static_cast<Status>(event.status), detail::ErrorDetailsAbi::adopt(std::exchange(event.details, nullptr)));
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

    explicit StreamSubscription(abi::Token subscription) noexcept : storedSubscription(subscription) {}

    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSubscription)) {
            (void)polyglue_stream_release(std::exchange(storedSubscription, {}));
        }
    }

    abi::Token storedSubscription{};
    std::uint64_t outstandingDemand = 0;
};

}  // namespace polyglue

#endif
