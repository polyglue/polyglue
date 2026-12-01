#ifndef POLYGLUE_STATUS_CODE_HPP
#define POLYGLUE_STATUS_CODE_HPP

#include <polyglue/abi.h>
#include <polyglue/status.hpp>

namespace polyglue {

// The C ABI carries a status as its numeric code, and C++ code sees the same value as a Status. A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
class StatusCode {
   public:
    static constexpr Status from(polyglue_status code) noexcept {
        if (code > POLYGLUE_STATUS_LAST) {
            return Status::InternalError;
        }

        return static_cast<Status>(code);
    }

    static constexpr polyglue_status code(Status status) noexcept {
        return static_cast<polyglue_status>(status);
    }
};

}  // namespace polyglue

#endif
