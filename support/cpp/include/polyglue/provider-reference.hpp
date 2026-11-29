#ifndef POLYGLUE_PROVIDER_REFERENCE_HPP
#define POLYGLUE_PROVIDER_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

class ProviderReference {
   public:
    explicit ProviderReference(pg_token owner) {
        const auto status = pg_provider_retain(owner, &owned_);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

    ~ProviderReference() {
        if (pg_provider_release(owned_) != PG_OK) {
            std::terminate();
        }
    }

    ProviderReference(const ProviderReference&) = delete;
    ProviderReference& operator=(const ProviderReference&) = delete;

    pg_token token() const noexcept { return owned_; }

   private:
    pg_token owned_{};
};

}  // namespace polyglue

#endif
