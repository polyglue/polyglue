#ifndef POLYGLUE_CANCELLATION_ABI_HPP
#define POLYGLUE_CANCELLATION_ABI_HPP

#include <polyglue/abi.h>

#include <polyglue/cancellation-token.hpp>

namespace polyglue::detail {

// Generated glue converts cancellation tokens to and from C observation tickets, which application code never sees.
class CancellationAbi {
   public:
    CancellationAbi() = delete;

    static CancellationToken retain(polyglue_token token) { return CancellationToken::retain(token); }

    // Takes ownership of a ticket that the caller would otherwise release.
    static CancellationToken adopt(polyglue_token token) noexcept { return CancellationToken(token); }

    static polyglue_token token(const CancellationToken& token) noexcept { return token.storedToken; }
};

}  // namespace polyglue::detail

#endif
