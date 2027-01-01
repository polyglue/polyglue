#ifndef POLYGLUE_JNI_HANDLE_HPP
#define POLYGLUE_JNI_HANDLE_HPP

#include <polyglue/abi.h>

#include <atomic>
#include <polyglue/jni/native.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::jni {

// A ticket of the runtime that an object of the JVM keeps, such as a provider or a shared buffer.
template <typename Owner>
class Handle : public Native {
   public:
    explicit Handle(Owner owner) noexcept : storedToken(owner.token()), storedOwner(std::move(owner)) {}

    // A ticket that the runtime lends for one call and ends itself.
    explicit Handle(abi::Token borrowed) noexcept : storedToken(borrowed) {}

    abi::Token token() const {
        if (storedReleased) {
            throw RuntimeError(Status::StaleHandle);
        }

        return storedToken;
    }

    // Another thread can use the token meanwhile, and the runtime refuses it then.
    void release() noexcept final {
        if (!storedReleased.exchange(true)) {
            const Owner released(std::move(storedOwner));
        }
    }

   private:
    const abi::Token storedToken;
    std::atomic<bool> storedReleased{false};
    Owner storedOwner;
};

}  // namespace polyglue::jni

#endif
