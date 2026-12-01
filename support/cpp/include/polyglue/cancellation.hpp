#ifndef POLYGLUE_CANCELLATION_HPP
#define POLYGLUE_CANCELLATION_HPP

#include <polyglue/abi.h>
#include <polyglue/cancellation.h>

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <utility>

namespace polyglue {

// A token observes cancellation and owns one retained observation ticket. Destroying it releases the ticket and never cancels.
class CancellationToken {
   public:
    static CancellationToken retain(polyglue_token token) {
        polyglue_token retained{};
        const auto status = polyglue_cancel_token_retain(token, &retained);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }

        return CancellationToken(retained);
    }

    // Takes ownership of a ticket that the caller would otherwise release.
    static CancellationToken adopt(polyglue_token token) noexcept { return CancellationToken(token); }

    CancellationToken(const CancellationToken& other) : CancellationToken(retain(other.storedToken)) {}
    CancellationToken(CancellationToken&& other) noexcept : storedToken(std::exchange(other.storedToken, {})) {}
    CancellationToken& operator=(CancellationToken other) noexcept {
        std::swap(storedToken, other.storedToken);
        return *this;
    }
    ~CancellationToken() {
        if (!polyglue_provider_is_empty(storedToken)) {
            (void)polyglue_cancel_token_release(storedToken);
        }
    }

    bool requested() const {
        std::uint8_t requested = 0;
        const auto status = polyglue_cancel_token_requested(storedToken, &requested);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }

        return requested != 0;
    }

    polyglue_token token() const noexcept { return storedToken; }

   private:
    explicit CancellationToken(polyglue_token token) noexcept : storedToken(token) {}

    polyglue_token storedToken{};
};

// Only the source can request cancellation. Destroying the source releases it without cancelling its tokens.
class CancellationSource {
   public:
    explicit CancellationSource(polyglue_token context) {
        const auto status = polyglue_cancel_source_create(context, &storedSource);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }

    CancellationSource(const CancellationSource&) = delete;
    CancellationSource& operator=(const CancellationSource&) = delete;
    ~CancellationSource() { (void)polyglue_cancel_source_release(storedSource); }

    CancellationToken token() const {
        polyglue_token token{};
        const auto status = polyglue_cancel_source_token(storedSource, &token);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }

        return CancellationToken::adopt(token);
    }

    void cancel() {
        const auto status = polyglue_cancel_source_request(storedSource);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }

   private:
    polyglue_token storedSource{};
};

}  // namespace polyglue

#endif
