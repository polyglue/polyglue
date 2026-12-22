#ifndef POLYGLUE_CANCELLATION_SOURCE_HPP
#define POLYGLUE_CANCELLATION_SOURCE_HPP

#include <polyglue/cancellation.h>

#include <polyglue/cancellation-abi.hpp>
#include <polyglue/cancellation-token.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue {

// Only the source can request cancellation. Destroying the source releases it without cancelling its tokens.
class CancellationSource {
   public:
    CancellationSource() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_cancel_source_create(detail::Runtime::context(), &storedSource, runtime.details()));
    }

    CancellationSource(const CancellationSource&) = delete;
    CancellationSource& operator=(const CancellationSource&) = delete;

    ~CancellationSource() { (void)polyglue_cancel_source_release(storedSource, nullptr); }

    CancellationToken token() const {
        abi::Token token{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_cancel_source_token(storedSource, &token, runtime.details()));

        return detail::CancellationAbi::adopt(token);
    }

    void cancel() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_cancel_source_request(storedSource, runtime.details()));
    }

   private:
    abi::Token storedSource{};
};

}  // namespace polyglue

#endif
