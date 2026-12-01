#ifndef POLYGLUE_CANCELLATION_TOKEN_HPP
#define POLYGLUE_CANCELLATION_TOKEN_HPP

#include <polyglue/abi.h>
#include <polyglue/cancellation.h>
#include <polyglue/status-code.hpp>

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <utility>

namespace polyglue {

namespace detail {

class CancellationAbi;

}  // namespace detail

// A token observes cancellation and owns one retained observation ticket. Destroying it releases the ticket and never cancels.
class CancellationToken {
   public:
    CancellationToken(const CancellationToken& other) : CancellationToken(retain(other.storedToken)) {}

    CancellationToken(CancellationToken&& other) noexcept : storedToken(std::exchange(other.storedToken, {})) {}

    CancellationToken& operator=(CancellationToken other) noexcept {
        std::swap(storedToken, other.storedToken);
        return *this;
    }

    ~CancellationToken() {
        if (!polyglue_provider_is_empty(storedToken)) {
            (void)StatusCode::from(polyglue_cancel_token_release(storedToken));
        }
    }

    bool requested() const {
        std::uint8_t requested = 0;
        const auto status = StatusCode::from(polyglue_cancel_token_requested(storedToken, &requested));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return requested != 0;
    }

   private:
    friend class detail::CancellationAbi;

    explicit CancellationToken(polyglue_token token) noexcept : storedToken(token) {}

    static CancellationToken retain(polyglue_token token) {
        polyglue_token retained{};
        const auto status = StatusCode::from(polyglue_cancel_token_retain(token, &retained));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return CancellationToken(retained);
    }

    polyglue_token storedToken{};
};

}  // namespace polyglue

#endif
