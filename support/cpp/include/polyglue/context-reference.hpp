#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue::detail {

class ContextReference {
   public:
    explicit ContextReference(polyglue_token ticket) {
        const auto status = polyglue_context_reference(ticket, &storedOwned);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }

    ~ContextReference() {
        if (polyglue_context_reference_release(storedOwned) != POLYGLUE_OK) {
            std::terminate();
        }
    }

    ContextReference(const ContextReference&) = delete;
    ContextReference& operator=(const ContextReference&) = delete;

    polyglue_token token() const noexcept { return storedOwned; }

   private:
    polyglue_token storedOwned{};
};

}  // namespace polyglue::detail

#endif
