#ifndef POLYGLUE_PROVIDER_SCOPE_HPP
#define POLYGLUE_PROVIDER_SCOPE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/status.hpp>
#include <vector>

namespace polyglue::detail {

// A provider scope owns the provider tickets exported for one call and releases them when the call ends.
class ProviderScope {
   public:
    explicit ProviderScope(abi::Token reference) noexcept : storedReference(reference) {}

    ~ProviderScope() {
        for (const auto owner : owners) {
            if (polyglue_provider_release(owner, nullptr) != Status::Ok) {
                std::terminate();
            }
        }
    }

    ProviderScope(const ProviderScope&) = delete;
    ProviderScope& operator=(const ProviderScope&) = delete;

    abi::Token reference() const noexcept { return storedReference; }

    abi::Token adopt(abi::Token owner) {
        try {
            owners.push_back(owner);
        } catch (...) {
            (void)polyglue_provider_release(owner, nullptr);
            throw;
        }

        return owner;
    }

   private:
    abi::Token storedReference;
    std::vector<abi::Token> owners;
};

}  // namespace polyglue::detail

#endif
