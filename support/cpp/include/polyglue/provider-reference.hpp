#ifndef POLYGLUE_PROVIDER_REFERENCE_HPP
#define POLYGLUE_PROVIDER_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

class ProviderReference {
   public:
    explicit ProviderReference(polyglue_token owner) {
        const auto status = polyglue_provider_retain(owner, &owned_);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    ~ProviderReference() {
        if (polyglue_provider_release(owned_) != POLYGLUE_OK) {
            std::terminate();
        }
    }

    ProviderReference(const ProviderReference&) = delete;
    ProviderReference& operator=(const ProviderReference&) = delete;

    polyglue_token token() const noexcept { return owned_; }

   private:
    polyglue_token owned_{};
};

}  // namespace polyglue

#endif
