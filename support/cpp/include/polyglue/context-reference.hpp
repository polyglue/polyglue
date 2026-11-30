#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

class ContextReference {
   public:
    explicit ContextReference(polyglue_token ticket) {
        const auto status = polyglue_context_reference(ticket, &owned_);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    ~ContextReference() {
        if (polyglue_context_reference_release(owned_) != POLYGLUE_OK) {
            std::terminate();
        }
    }

    ContextReference(const ContextReference&) = delete;
    ContextReference& operator=(const ContextReference&) = delete;

    polyglue_token token() const noexcept { return owned_; }

   private:
    polyglue_token owned_{};
};

}  // namespace polyglue

#endif
