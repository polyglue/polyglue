#ifndef POLYGLUE_WEAK_REF_ABI_HPP
#define POLYGLUE_WEAK_REF_ABI_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <memory>
#include <polyglue/object.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/weak-ref.hpp>
#include <utility>

namespace polyglue::detail {

// Moves weak references to and from the tickets of the C ABI.
class WeakRefAbi {
   public:
    template <typename T>
    static WeakRef<T> retain(abi::Token weak) {
        WeakRef<T> reference;
        reference.keep(WeakOwner::retain(weak).release());
        return reference;
    }

    template <typename T>
    static WeakOwner bind(const WeakRef<T>& reference) {
        if (reference.storedWeak) {
            return WeakOwner::retain(reference.storedWeak->token());
        }

        if (reference.empty()) {
            throw RuntimeError(Status::InvalidArgument);
        }

        auto object = std::make_unique<std::weak_ptr<T>>(reference.storedObject);
        abi::Payload payload{object.get(), WeakRefAbi::destroy<T>, sizeof(std::weak_ptr<T>)};
        abi::Token weak{};
        RuntimeCall runtime;
        runtime.require(polyglue_weak_create(Runtime::context(), &payload, WeakRefAbi::lock<T>, &weak, runtime.details()));
        (void)object.release();
        return WeakOwner(weak);
    }

   private:
    template <typename T>
    static void POLYGLUE_CALL destroy(void* object) noexcept {
        const std::unique_ptr<std::weak_ptr<T>> owned(static_cast<std::weak_ptr<T>*>(object));
    }

    template <typename T>
    static abi::Status POLYGLUE_CALL lock(void* object, abi::Token* owner, std::uint32_t* present) noexcept {
        try {
            const auto locked = static_cast<const std::weak_ptr<T>*>(object)->lock();

            if (locked) {
                *owner = Object<T>::bind(locked).release();
                *present = 1;
            }

            return Status::Ok;
        } catch (const RuntimeError& error) {
            return error.status();
        } catch (...) {
            return Status::ResourceExhausted;
        }
    }
};

}  // namespace polyglue::detail

#endif
