#ifndef POLYGLUE_STREAM_SUBSCRIPTION_HPP
#define POLYGLUE_STREAM_SUBSCRIPTION_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-signal.hpp>
#include <utility>

namespace polyglue {

template <typename T>
class StreamSource;

template <typename T>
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
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_request(storedSubscription, count, runtime.details()));

        // The core counts only the demand its producer has not used, so this count of undelivered items saturates instead of wrapping to zero.
        outstandingDemand = count > UINT64_MAX - outstandingDemand ? UINT64_MAX : outstandingDemand + count;
    }

    void cancel() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_cancel(storedSubscription, runtime.details()));
    }

    // Returns the next item, or no value after a normal end. A failed or cancelled stream throws its status. It requests one item itself when no earlier request is outstanding, so a reader never waits for an item nobody asked for.
    std::optional<T> next() {
        if (outstandingDemand == 0) {
            request(1);
        }

        for (;;) {
            abi::StreamEvent event{};
            const auto status = static_cast<Status>(polyglue_stream_pull(storedSubscription, &event, nullptr));

            if (status == Status::NotReady) {
                detail::StreamSignal::wait(storedSubscription, polyglue_stream_watch);
                continue;
            }

            if (status != Status::Ok) {
                throw RuntimeError(status);
            }

            // The event owns its item or its failure until it leaves this scope.
            const std::unique_ptr<void, abi::Destroy> item(event.item.data, event.item.destroy);

            if (event.kind == abi::streamItem) {
                outstandingDemand -= outstandingDemand == 0 ? 0 : 1;
                return std::move(*static_cast<T*>(event.item.data));
            }

            if (event.status != Status::Ok) {
                abi::ErrorDetails* details = nullptr;
                polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(event.item.data), &details);
                throw RuntimeError(static_cast<Status>(event.status), detail::ErrorDetailsAbi::adopt(details));
            }

            return std::nullopt;
        }
    }

    // Calls ready once when next has an answer, so a reader without a thread, as in WebAssembly, reads then instead of waiting in next. It requests one item itself when no earlier request is outstanding. It runs at once when the answer is already there, and it must not throw.
    void watch(std::function<void()> ready) {
        if (outstandingDemand == 0) {
            request(1);
        }

        auto owned = std::make_unique<std::function<void()>>(std::move(ready));
        abi::Notification notification{owned.get(), StreamSubscription::notify, StreamSubscription::forget};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_watch(storedSubscription, &notification, runtime.details()));
        (void)owned.release();
    }

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept { (*static_cast<std::function<void()>*>(data))(); }

    static void POLYGLUE_CALL forget(void* data) noexcept { const std::unique_ptr<std::function<void()>> owned(static_cast<std::function<void()>*>(data)); }

    friend class StreamSource<T>;

    explicit StreamSubscription(abi::Token subscription) noexcept : storedSubscription(subscription) {}

    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSubscription)) {
            (void)polyglue_stream_release(std::exchange(storedSubscription, {}), nullptr);
        }
    }

    abi::Token storedSubscription{};
    std::uint64_t outstandingDemand = 0;
};

}  // namespace polyglue

#endif
