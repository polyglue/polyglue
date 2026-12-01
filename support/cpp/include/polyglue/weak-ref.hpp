#ifndef POLYGLUE_WEAK_REF_HPP
#define POLYGLUE_WEAK_REF_HPP

#include <polyglue/abi.h>
#include <polyglue/provider-proxy.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/weak-handle.hpp>
#include <polyglue/weak-traits.hpp>

#include <cstdint>
#include <memory>
#include <utility>

namespace polyglue {

namespace detail {
class WeakRefAbi;
}

// A weak reference names an implementation without keeping it alive. Locking it returns an owning reference while the implementation lives, or no value after its last owner has gone.
template <typename T>
class WeakRef {
   public:
    WeakRef() = default;

    // Only a reference that crosses as a provider can be weakened, such as a reference received from another language or a wrapped local provider.
    explicit WeakRef(const std::shared_ptr<T>& strong) {
        const auto* proxy = dynamic_cast<const detail::ProviderProxy*>(strong.get());

        if (proxy == nullptr) {
            throw RuntimeError(Status::InvalidArgument);
        }

        polyglue_token weak{};
        const auto status = StatusCode::from(polyglue_provider_weaken(proxy->token(), &weak));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        storedHandle = std::make_shared<const detail::WeakHandle>(weak);
    }

    bool empty() const noexcept { return !storedHandle; }

    std::shared_ptr<T> lock() const {
        if (!storedHandle) {
            return nullptr;
        }

        polyglue_token owner{};
        std::uint32_t present = 0;
        const auto status = StatusCode::from(polyglue_weak_upgrade(storedHandle->token(), &owner, &present));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        if (present == 0) {
            return nullptr;
        }

        // The opened reference retains the provider for itself, so the upgraded owner ends here whether opening succeeds or fails.
        std::shared_ptr<T> value;

        try {
            value = detail::WeakTraits<T>::open(owner);
        } catch (...) {
            (void)polyglue_provider_release(owner);
            throw;
        }

        const auto released = StatusCode::from(polyglue_provider_release(owner));

        if (released != Status::Ok) {
            throw RuntimeError(released);
        }

        return value;
    }

   private:
    friend class detail::WeakRefAbi;

    explicit WeakRef(std::shared_ptr<const detail::WeakHandle> handle) noexcept : storedHandle(std::move(handle)) {}

    std::shared_ptr<const detail::WeakHandle> storedHandle;
};

}  // namespace polyglue

#endif
