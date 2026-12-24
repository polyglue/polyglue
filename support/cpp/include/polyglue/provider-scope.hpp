#ifndef POLYGLUE_PROVIDER_SCOPE_HPP
#define POLYGLUE_PROVIDER_SCOPE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
#include <vector>

namespace polyglue::detail {

// A provider scope owns the provider tickets exported for one call and releases them when the call ends.
class ProviderScope {
   public:
    // A call names its context, and what C++ binds for the call belongs to the attachment of C++.
    explicit ProviderScope(abi::Token context) noexcept : ProviderScope(context, false) {}

    // The providers belong to the given scope itself, such as an attachment the application opened.
    static ProviderScope within(abi::Token scope) noexcept { return ProviderScope(scope, true); }

    ~ProviderScope() {
        for (const auto owner : owners) {
            if (polyglue_provider_release(owner, nullptr) != Status::Ok) {
                std::terminate();
            }
        }
    }

    ProviderScope(const ProviderScope&) = delete;
    ProviderScope& operator=(const ProviderScope&) = delete;

    // The scope that owns the providers bound for the call.
    abi::Token reference() const { return storedExact ? storedReference : Runtime::scope(storedReference); }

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
    ProviderScope(abi::Token reference, bool exact) noexcept : storedReference(reference), storedExact(exact) {}

    abi::Token storedReference;
    bool storedExact;
    std::vector<abi::Token> owners;
};

}  // namespace polyglue::detail

#endif
