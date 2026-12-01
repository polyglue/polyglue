#ifndef POLYGLUE_PROVIDER_SCOPE_HPP
#define POLYGLUE_PROVIDER_SCOPE_HPP

#include <polyglue/abi.h>
#include <polyglue/status-code.hpp>

#include <exception>
#include <vector>

namespace polyglue::detail {

// A provider scope owns the provider tickets exported for one call and releases them when the call ends.
class ProviderScope {
   public:
    explicit ProviderScope(polyglue_token reference) noexcept : storedReference(reference) {}

    ~ProviderScope() {
        for (const auto owner : owners) {
            if (StatusCode::from(polyglue_provider_release(owner)) != Status::Ok) {
                std::terminate();
            }
        }
    }

    ProviderScope(const ProviderScope&) = delete;
    ProviderScope& operator=(const ProviderScope&) = delete;

    polyglue_token reference() const noexcept { return storedReference; }

    polyglue_token adopt(polyglue_token owner) {
        try {
            owners.push_back(owner);
        } catch (...) {
            (void)StatusCode::from(polyglue_provider_release(owner));
            throw;
        }

        return owner;
    }

   private:
    polyglue_token storedReference;
    std::vector<polyglue_token> owners;
};

}  // namespace polyglue::detail

#endif
