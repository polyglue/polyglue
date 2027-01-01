#ifndef POLYGLUE_STREAM_ABI_HPP
#define POLYGLUE_STREAM_ABI_HPP

#include <polyglue/bridge.h>

#include <polyglue/runtime.hpp>
#include <polyglue/stream-source.hpp>
#include <utility>

namespace polyglue::detail {

class StreamOwner {
   public:
    explicit StreamOwner(abi::Token token) noexcept : storedToken(token) {}
    StreamOwner(const StreamOwner&) = delete;
    StreamOwner& operator=(const StreamOwner&) = delete;
    ~StreamOwner() { polyglue_stream_clear(&storedToken); }

    abi::Token token() const noexcept { return storedToken; }
    abi::Token release() noexcept { return std::exchange(storedToken, {}); }

   private:
    abi::Token storedToken;
};

// Moves stream sources to and from the tickets of the C ABI.
class StreamAbi {
   public:
    // A stream has one source, so the ticket moves to the source.
    template <typename T>
    static StreamSource<T> adopt(abi::Token owner) {
        StreamSource<T> source(owner);
        Runtime::hold(owner);
        return source;
    }

    template <typename T>
    static abi::Token release(StreamSource<T>& source) noexcept {
        return std::exchange(source.storedSource, {});
    }
};

}  // namespace polyglue::detail

#endif
