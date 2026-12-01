#ifndef POLYGLUE_ABI_ARGUMENT_HPP
#define POLYGLUE_ABI_ARGUMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/token.hpp>

#include "token-output.hpp"

namespace polyglue {

// Converts each C argument of an entry point to the type the runtime takes. A writable C token becomes an output, and every other argument passes unchanged.
class AbiArgument {
   public:
    static TokenOutput forward(polyglue_token& token) noexcept { return TokenOutput(token); }
    static detail::Token forward(const polyglue_token& token) noexcept { return detail::Token(token); }
    static detail::Token forward(polyglue_token&& token) noexcept { return detail::Token(token); }

    template <typename T>
    static T&& forward(T&& value) noexcept {
        return static_cast<T&&>(value);
    }
};

}  // namespace polyglue

#endif
