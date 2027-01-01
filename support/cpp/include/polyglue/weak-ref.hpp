#ifndef POLYGLUE_WEAK_REF_HPP
#define POLYGLUE_WEAK_REF_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <memory>
#include <polyglue/object.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/provider-proxy.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>

namespace polyglue {

namespace detail {

class WeakRefAbi;

}  // namespace detail

// A weak reference names an object without keeping it alive. Locking it returns the object while it lives, and nullptr afterwards.
template <typename T>
class WeakRef {
   public:
    WeakRef() = default;

    // An object of another language lives as long as its last owner in any language. A service reference names the implementation its slot holds now.
    explicit WeakRef(const std::shared_ptr<T>& object) {
        if (!object) {
            throw RuntimeError(Status::InvalidArgument);
        }

        if (const auto* proxy = dynamic_cast<const detail::ProviderProxy*>(object.get())) {
            abi::Token weak{};
            detail::RuntimeCall runtime;
            runtime.require(polyglue_provider_weaken(proxy->token(), &weak, runtime.details()));
            keep(weak);
        } else {
            storedObject = object;
        }
    }

    bool empty() const noexcept { return !storedWeak && !storedObject.owner_before(std::weak_ptr<T>()) && !std::weak_ptr<T>().owner_before(storedObject); }

    std::shared_ptr<T> lock() const {
        if (!storedWeak) {
            return storedObject.lock();
        }

        abi::Token owner{};
        std::uint32_t present = 0;
        detail::RuntimeCall runtime;
        runtime.require(polyglue_weak_upgrade(storedWeak->token(), &owner, &present, runtime.details()));
        const detail::Owner owned(owner);
        return present == 0 ? nullptr : detail::Object<T>::open(owned.token());
    }

   private:
    friend class detail::WeakRefAbi;

    void keep(abi::Token weak) {
        storedWeak = std::make_shared<const detail::WeakOwner>(weak);
        detail::Runtime::hold(weak);
    }

    // An object of this program, or the ticket of one of another language.
    std::weak_ptr<T> storedObject;
    std::shared_ptr<const detail::WeakOwner> storedWeak;
};

}  // namespace polyglue

#endif
