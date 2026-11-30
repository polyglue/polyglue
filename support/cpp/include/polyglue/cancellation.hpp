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
    static CancellationToken retain(pg_token token) {
        pg_token retained{};
        const auto status = pg_cancel_token_retain(token, &retained);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return CancellationToken(retained);
    }

    // Takes ownership of a ticket that the caller would otherwise release.
    static CancellationToken adopt(pg_token token) noexcept { return CancellationToken(token); }

    CancellationToken(const CancellationToken& other) : CancellationToken(retain(other.token_)) {}
    CancellationToken(CancellationToken&& other) noexcept : token_(std::exchange(other.token_, {})) {}
    CancellationToken& operator=(CancellationToken other) noexcept {
        std::swap(token_, other.token_);
        return *this;
    }
    ~CancellationToken() {
        if (!pg_provider_is_empty(token_)) {
            (void)pg_cancel_token_release(token_);
        }
    }

    bool requested() const {
        std::uint8_t requested = 0;
        const auto status = pg_cancel_token_requested(token_, &requested);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return requested != 0;
    }

    pg_token token() const noexcept { return token_; }

   private:
    explicit CancellationToken(pg_token token) noexcept : token_(token) {}

    pg_token token_{};
};

// Only the source can request cancellation. Destroying the source releases it without cancelling its tokens.
class CancellationSource {
   public:
    explicit CancellationSource(pg_token context) {
        const auto status = pg_cancel_source_create(context, &source_);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

    CancellationSource(const CancellationSource&) = delete;
    CancellationSource& operator=(const CancellationSource&) = delete;
    ~CancellationSource() { (void)pg_cancel_source_release(source_); }

    CancellationToken token() const {
        pg_token token{};
        const auto status = pg_cancel_source_token(source_, &token);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return CancellationToken::adopt(token);
    }

    void cancel() {
        const auto status = pg_cancel_source_request(source_);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

   private:
    pg_token source_{};
};

}  // namespace polyglue

#endif
