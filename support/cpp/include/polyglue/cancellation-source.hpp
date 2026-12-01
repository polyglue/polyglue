#ifndef POLYGLUE_CANCELLATION_SOURCE_HPP
#define POLYGLUE_CANCELLATION_SOURCE_HPP

#include <polyglue/cancellation.h>

#include <polyglue/cancellation-abi.hpp>
#include <polyglue/cancellation-token.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>

namespace polyglue {

// Only the source can request cancellation. Destroying the source releases it without cancelling its tokens.
class CancellationSource {
   public:
    CancellationSource() {
        const auto status = polyglue_cancel_source_create(detail::Runtime::context(), &storedSource);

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

        return detail::CancellationAbi::adopt(token);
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
