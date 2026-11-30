#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

class ContextReference {
   public:
    explicit ContextReference(polyglue_token ticket) {
        const auto status = polyglue_context_reference(ticket, &stored_owned);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    ~ContextReference() {
        if (polyglue_context_reference_release(stored_owned) != POLYGLUE_OK) {
            std::terminate();
        }
    }

    ContextReference(const ContextReference&) = delete;
    ContextReference& operator=(const ContextReference&) = delete;

    polyglue_token token() const noexcept { return stored_owned; }

   private:
    polyglue_token stored_owned{};
};

}  // namespace polyglue

#endif
