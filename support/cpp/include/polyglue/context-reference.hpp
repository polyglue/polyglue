#ifndef POLYGLUE_CONTEXT_REFERENCE_HPP
#define POLYGLUE_CONTEXT_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

class ContextReference {
   public:
    explicit ContextReference(abi::Token ticket) {
        const auto status = static_cast<Status>(polyglue_context_reference(ticket, &storedOwned));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    ~ContextReference() {
        if (polyglue_context_reference_release(storedOwned) != Status::Ok) {
            std::terminate();
        }
    }

    ContextReference(const ContextReference&) = delete;
    ContextReference& operator=(const ContextReference&) = delete;

    abi::Token token() const noexcept { return storedOwned; }

   private:
    abi::Token storedOwned{};
};

}  // namespace polyglue::detail

#endif
