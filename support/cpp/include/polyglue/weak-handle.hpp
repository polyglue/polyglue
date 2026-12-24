#ifndef POLYGLUE_WEAK_HANDLE_HPP
#define POLYGLUE_WEAK_HANDLE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// Owns one weak ticket of the C ABI and releases it with the last copy of the reference that holds it.
class WeakHandle {
   public:
    explicit WeakHandle(abi::Token weak) : storedWeak(weak) {
        try {
            Runtime::hold(weak);
        } catch (...) {
            (void)polyglue_weak_release(weak, nullptr);
            throw;
        }
    }

    ~WeakHandle() {
        if (polyglue_weak_release(storedWeak, nullptr) != Status::Ok) {
            std::terminate();
        }
    }

    WeakHandle(const WeakHandle&) = delete;
    WeakHandle& operator=(const WeakHandle&) = delete;

    abi::Token token() const noexcept { return storedWeak; }

   private:
    abi::Token storedWeak;
};

}  // namespace polyglue::detail

#endif
