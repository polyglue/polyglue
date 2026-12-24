#ifndef POLYGLUE_STREAM_ABI_HPP
#define POLYGLUE_STREAM_ABI_HPP

#include <polyglue/abi.h>

#include <polyglue/runtime.hpp>
#include <polyglue/stream-source.hpp>
#include <utility>

namespace polyglue::detail {

// Generated glue moves stream sources to and from C stream tickets, which application code never sees.
class StreamAbi {
   public:
    StreamAbi() = delete;

    template <typename Source>
    static Source adopt(abi::Token* owner) {
        Source source(std::exchange(*owner, {}));
        Runtime::hold(source.storedSource);
        return source;
    }

    template <typename Source>
    [[nodiscard]] static abi::Token release(Source& source) noexcept {
        return std::exchange(source.storedSource, {});
    }
};

}  // namespace polyglue::detail

#endif
