#ifndef POLYGLUE_STREAM_SOURCE_HPP
#define POLYGLUE_STREAM_SOURCE_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-producer.hpp>
#include <polyglue/stream-subscription.hpp>
#include <utility>

namespace polyglue {

namespace detail {

class StreamAbi;

}  // namespace detail

template <typename T>
class StreamSource {
   public:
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
    static std::pair<StreamProducer<T>, StreamSource> create() { return open(abi::streamDefaultCapacity); }

    static std::pair<StreamProducer<T>, StreamSource> create(std::uint32_t capacity) { return open(capacity); }

    StreamSubscription<T> subscribe() {
        abi::Token subscription{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_subscribe(storedSource, &subscription, runtime.details()));

        StreamSubscription<T> reader(subscription);
        detail::Runtime::hold(subscription);
        return reader;
    }

   private:
    friend class detail::StreamAbi;

    explicit StreamSource(abi::Token source) noexcept : storedSource(source) {}

    static std::pair<StreamProducer<T>, StreamSource> open(std::uint32_t capacity) {
        abi::Token producer{};
        abi::Token source{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_stream_create(detail::Runtime::context(), capacity, &producer, &source, runtime.details()));

        return {StreamProducer<T>(producer), StreamSource(source)};
    }

    void reset() noexcept {
        if (!polyglue_provider_is_empty(storedSource)) {
            (void)polyglue_stream_release(std::exchange(storedSource, {}), nullptr);
        }
    }

    abi::Token storedSource{};
};

}  // namespace polyglue

#endif
