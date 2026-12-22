#ifndef POLYGLUE_STREAM_PRODUCER_HPP
#define POLYGLUE_STREAM_PRODUCER_HPP

#include <polyglue/stream.h>

#include <functional>
#include <memory>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-signal.hpp>
#include <string_view>
#include <utility>

namespace polyglue {

template <typename T, typename Traits>
class StreamSource;

template <typename T, typename Traits>
class StreamProducer {
   public:
    StreamProducer(StreamProducer&& other) noexcept : storedProducer(std::exchange(other.storedProducer, {})) {}
    StreamProducer& operator=(StreamProducer&&) = delete;

    ~StreamProducer() {
        if (!polyglue_provider_is_empty(storedProducer)) {
            (void)polyglue_stream_release(storedProducer, nullptr);
        }
    }

    Status offer(const T& value) { return Traits::offer(storedProducer, value); }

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

    // Calls ready once when the reader may take another item or has cancelled, so a producer without a thread, as in WebAssembly, offers again then instead of waiting in send. It runs at once when the reader is already waiting, and it must not throw.
    Status watch(std::function<void()> ready) {
        auto owned = std::make_unique<std::function<void()>>(std::move(ready));
        abi::Notification notification{owned.get(), StreamProducer::notify, StreamProducer::forget};
        const auto status = static_cast<Status>(polyglue_stream_producer_watch(storedProducer, &notification, nullptr));

        if (status == Status::Ok) {
            (void)owned.release();
        }

        return status;
    }

    Status end(Status status = Status::Ok) noexcept { return static_cast<Status>(polyglue_stream_end(storedProducer, status, nullptr)); }

    // Ends the stream with a failure the reader receives with this safe message. Without memory for the message it still ends with the status.
    Status fail(Status status, std::string_view message) noexcept {
        abi::ErrorDetails* details = nullptr;
        detail::ErrorDetailsAbi::publish(&details, status, "", "provider", message);

        if (details == nullptr) {
            return end(status);
        }

        return static_cast<Status>(polyglue_stream_fail(storedProducer, details, nullptr));
    }

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept { (*static_cast<std::function<void()>*>(data))(); }

    static void POLYGLUE_CALL forget(void* data) noexcept { const std::unique_ptr<std::function<void()>> owned(static_cast<std::function<void()>*>(data)); }

    friend class StreamSource<T, Traits>;

    explicit StreamProducer(abi::Token producer) noexcept : storedProducer(producer) {}

    abi::Token storedProducer{};
};

}  // namespace polyglue

#endif
