#ifndef POLYGLUE_PROVIDER_SCOPE_HPP
#define POLYGLUE_PROVIDER_SCOPE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <memory>
#include <vector>

namespace polyglue {

// A provider box keeps a bound provider returnable to its caller until binding succeeds.
template <typename T>
struct ProviderBox {
    std::unique_ptr<T> value;
};

// A provider scope owns the provider tickets exported for one call and releases them when the call ends.
class ProviderScope {
   public:
    explicit ProviderScope(polyglue_token reference) noexcept : storedReference(reference) {}

    ~ProviderScope() {
        for (const auto owner : owners) {
            if (polyglue_provider_release(owner) != POLYGLUE_OK) {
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
            (void)polyglue_provider_release(owner);
            throw;
        }

        return owner;
    }

   private:
    polyglue_token storedReference;
    std::vector<polyglue_token> owners;
};

}  // namespace polyglue

#endif
