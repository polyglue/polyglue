#ifndef POLYGLUE_WEAK_HANDLE_HPP
#define POLYGLUE_WEAK_HANDLE_HPP

#include <polyglue/abi.h>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>

#include <exception>

namespace polyglue::detail {

// Owns one weak ticket of the C ABI and releases it with the last copy of the reference that holds it.
class WeakHandle {
   public:
    explicit WeakHandle(polyglue_token weak) noexcept : storedWeak(weak) {}

    ~WeakHandle() {
        if (StatusCode::from(polyglue_weak_release(storedWeak)) != Status::Ok) {
            std::terminate();
        }
    }

    WeakHandle(const WeakHandle&) = delete;
    WeakHandle& operator=(const WeakHandle&) = delete;

    polyglue_token token() const noexcept { return storedWeak; }

   private:
    polyglue_token storedWeak;
};

}  // namespace polyglue::detail

#endif
