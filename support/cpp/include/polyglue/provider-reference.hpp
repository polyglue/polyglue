#ifndef POLYGLUE_PROVIDER_REFERENCE_HPP
#define POLYGLUE_PROVIDER_REFERENCE_HPP

#include <polyglue/abi.h>
#include <polyglue/status-code.hpp>

#include <exception>
#include <polyglue/runtime-error.hpp>

namespace polyglue::detail {

class ProviderReference {
   public:
    explicit ProviderReference(polyglue_token owner) {
        const auto status = StatusCode::from(polyglue_provider_retain(owner, &storedOwned));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    ~ProviderReference() {
        if (StatusCode::from(polyglue_provider_release(storedOwned)) != Status::Ok) {
            std::terminate();
        }
    }

    ProviderReference(const ProviderReference&) = delete;
    ProviderReference& operator=(const ProviderReference&) = delete;

    polyglue_token token() const noexcept { return storedOwned; }

   private:
    polyglue_token storedOwned{};
};

}  // namespace polyglue::detail

#endif
