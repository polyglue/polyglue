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
    explicit ProviderScope(pg_token reference) noexcept : reference_(reference) {}

    ~ProviderScope() {
        for (const auto owner : owners_) {
            if (pg_provider_release(owner) != PG_OK) {
                std::terminate();
            }
        }
    }

    ProviderScope(const ProviderScope&) = delete;
    ProviderScope& operator=(const ProviderScope&) = delete;

    pg_token reference() const noexcept { return reference_; }

    pg_token adopt(pg_token owner) {
        try {
            owners_.push_back(owner);
        } catch (...) {
            (void)pg_provider_release(owner);
            throw;
        }

        return owner;
    }

   private:
    pg_token reference_;
    std::vector<pg_token> owners_;
};

}  // namespace polyglue

#endif
