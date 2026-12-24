#ifndef POLYGLUE_PROVIDER_REFERENCE_HPP
#define POLYGLUE_PROVIDER_REFERENCE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

class ProviderReference {
   public:
    explicit ProviderReference(abi::Token owner) {
        RuntimeCall runtime;
        runtime.require(polyglue_provider_retain(owner, &storedOwned, runtime.details()));

        try {
            Runtime::hold(storedOwned);
        } catch (...) {
            (void)polyglue_provider_release(storedOwned, nullptr);
            throw;
        }
    }

    ~ProviderReference() {
        if (polyglue_provider_release(storedOwned, nullptr) != Status::Ok) {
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
