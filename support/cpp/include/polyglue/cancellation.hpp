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
            throw RuntimeError(status);
        }

        return CancellationToken(retained);
    }

    // Takes ownership of a ticket that the caller would otherwise release.
    static CancellationToken adopt(polyglue_token token) noexcept { return CancellationToken(token); }

    CancellationToken(const CancellationToken& other) : CancellationToken(retain(other.stored_token)) {}
    CancellationToken(CancellationToken&& other) noexcept : stored_token(std::exchange(other.stored_token, {})) {}
    CancellationToken& operator=(CancellationToken other) noexcept {
        std::swap(stored_token, other.stored_token);
        return *this;
    }
    ~CancellationToken() {
        if (!polyglue_provider_is_empty(stored_token)) {
            (void)polyglue_cancel_token_release(stored_token);
        }
    }

    bool requested() const {
        std::uint8_t requested = 0;
        const auto status = polyglue_cancel_token_requested(stored_token, &requested);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        return requested != 0;
    }

    polyglue_token token() const noexcept { return stored_token; }

   private:
    explicit CancellationToken(polyglue_token token) noexcept : stored_token(token) {}

    polyglue_token stored_token{};
};

// Only the source can request cancellation. Destroying the source releases it without cancelling its tokens.
class CancellationSource {
   public:
    explicit CancellationSource(polyglue_token context) {
        const auto status = polyglue_cancel_source_create(context, &stored_source);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    CancellationSource(const CancellationSource&) = delete;
    CancellationSource& operator=(const CancellationSource&) = delete;
    ~CancellationSource() { (void)polyglue_cancel_source_release(stored_source); }

    CancellationToken token() const {
        polyglue_token token{};
        const auto status = polyglue_cancel_source_token(stored_source, &token);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }

        return CancellationToken::adopt(token);
    }

    void cancel() {
        const auto status = polyglue_cancel_source_request(stored_source);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

   private:
    polyglue_token stored_source{};
};

}  // namespace polyglue

#endif
