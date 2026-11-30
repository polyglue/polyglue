#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

class ContextReference {
   public:
    explicit ContextReference(pg_token ticket) {
        const auto status = pg_context_reference(ticket, &owned_);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

    ~ContextReference() {
        if (pg_context_reference_release(owned_) != PG_OK) {
            std::terminate();
        }
    }

    ContextReference(const ContextReference&) = delete;
    ContextReference& operator=(const ContextReference&) = delete;

    pg_token token() const noexcept { return owned_; }

   private:
    pg_token owned_{};
};

}  // namespace polyglue

#endif
