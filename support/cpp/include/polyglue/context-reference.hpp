#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>
#include <polyglue/status-code.hpp>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue::detail {

class ContextReference {
   public:
    explicit ContextReference(polyglue_token ticket) {
        const auto status = StatusCode::from(polyglue_context_reference(ticket, &storedOwned));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    ~ContextReference() {
        if (StatusCode::from(polyglue_context_reference_release(storedOwned)) != Status::Ok) {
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
