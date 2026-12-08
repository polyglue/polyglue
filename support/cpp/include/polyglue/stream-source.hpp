#ifndef POLYGLUE_STREAM_SOURCE_HPP
#define POLYGLUE_STREAM_SOURCE_HPP

#include <polyglue/stream.h>

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-producer.hpp>
#include <polyglue/stream-subscription.hpp>
#include <utility>

namespace polyglue {

namespace detail {

class StreamAbi;

}  // namespace detail

template <typename T, typename Traits>
class StreamSource {
   public:
    using Value = T;
    using Codec = Traits;

    StreamSource(StreamSource&& other) noexcept : storedSource(std::exchange(other.storedSource, {})) {}

    StreamSource& operator=(StreamSource&& other) noexcept {
        if (this != &other) {
            reset();
            storedSource = std::exchange(other.storedSource, {});
        }

        return *this;
    }

    ~StreamSource() { reset(); }

    // A new stream belongs to the process runtime, like every service. The default capacity is the C ABI default.
    static std::pair<StreamProducer<T, Traits>, StreamSource> create() { return open(abi::streamDefaultCapacity); }

    static std::pair<StreamProducer<T, Traits>, StreamSource> create(std::uint32_t capacity) { return open(capacity); }

    StreamSubscription<T, Traits> subscribe() {
        abi::Token subscription{};
        const auto status = static_cast<Status>(polyglue_stream_subscribe(storedSource, &subscription));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return StreamSubscription<T, Traits>(subscription);
    }

   private:
    friend class detail::StreamAbi;

    explicit StreamSource(abi::Token source) noexcept : storedSource(source) {}

    static std::pair<StreamProducer<T, Traits>, StreamSource> open(std::uint32_t capacity) {
        abi::Token producer{};
        abi::Token source{};
        const auto status = static_cast<Status>(polyglue_stream_create(detail::Runtime::context(), capacity, &producer, &source));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return {StreamProducer<T, Traits>(producer), StreamSource(source)};
    }

    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSource)) {
            (void)polyglue_stream_release(std::exchange(storedSource, {}));
        }
    }

    abi::Token storedSource{};
};

}  // namespace polyglue

#endif
