#ifndef POLYGLUE_WEAK_REF_ABI_HPP
#define POLYGLUE_WEAK_REF_ABI_HPP

#include <polyglue/abi.h>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/weak-handle.hpp>
#include <polyglue/weak-ref.hpp>

#include <memory>

namespace polyglue::detail {

// Converts weak references at the C boundary. A received weak ticket is copied, so the reference outlives the call, and a sent one is lent for the call.
class WeakRefAbi {
   public:
    template <typename T>
    static WeakRef<T> retain(polyglue_token weak) {
        polyglue_token copy{};
        const auto status = StatusCode::from(polyglue_weak_retain(weak, &copy));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return WeakRef<T>(std::make_shared<const WeakHandle>(copy));
    }

    template <typename T>
    static polyglue_token token(const WeakRef<T>& value) {
        if (!value.storedHandle) {
            throw RuntimeError(Status::InvalidArgument);
        }

        return value.storedHandle->token();
    }
};

}  // namespace polyglue::detail

#endif
