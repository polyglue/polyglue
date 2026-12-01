#ifndef POLYGLUE_STREAM_PRODUCER_HPP
#define POLYGLUE_STREAM_PRODUCER_HPP

#include <polyglue/stream.h>
#include <polyglue/status-code.hpp>

#include <polyglue/runtime-error.hpp>
#include <polyglue/stream-signal.hpp>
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
            (void)StatusCode::from(polyglue_stream_release(storedProducer));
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
    friend class StreamSource<T, Traits>;

    explicit StreamProducer(polyglue_token producer) noexcept : storedProducer(producer) {}

    polyglue_token storedProducer{};
};

}  // namespace polyglue

#endif
