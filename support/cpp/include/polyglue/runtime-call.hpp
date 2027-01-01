#ifndef POLYGLUE_RUNTIME_CALL_HPP
#define POLYGLUE_RUNTIME_CALL_HPP

#include <polyglue/error-details.h>

#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::detail {

// Owns the error details of one runtime function until its status is checked, so a failure throws with them and no path leaks them.
class RuntimeCall {
   public:
    RuntimeCall() = default;
    RuntimeCall(const RuntimeCall&) = delete;
    RuntimeCall& operator=(const RuntimeCall&) = delete;

    ~RuntimeCall() { polyglue_error_details_destroy(storedDetails); }

    abi::ErrorDetails** details() noexcept { return &storedDetails; }

    void require(abi::Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(static_cast<Status>(status), ErrorDetailsAbi::adopt(std::exchange(storedDetails, nullptr)));
        }
    }

   private:
    abi::ErrorDetails* storedDetails = nullptr;
};

}  // namespace polyglue::detail

#endif
