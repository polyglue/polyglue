#ifndef POLYGLUE_PROVIDER_REFERENCE_HPP
#define POLYGLUE_PROVIDER_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

class ProviderReference {
   public:
    explicit ProviderReference(abi::Token owner) {
        const auto status = static_cast<Status>(polyglue_provider_retain(owner, &storedOwned));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    ~ProviderReference() {
        if (polyglue_provider_release(storedOwned) != Status::Ok) {
            std::terminate();
        }
    }

    ProviderReference(const ProviderReference&) = delete;
    ProviderReference& operator=(const ProviderReference&) = delete;

    abi::Token token() const noexcept { return storedOwned; }

   private:
    abi::Token storedOwned{};
};

}  // namespace polyglue::detail

#endif
