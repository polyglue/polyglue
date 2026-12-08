#ifndef POLYGLUE_STATUS_CODE_HPP
#define POLYGLUE_STATUS_CODE_HPP

#include <cstdint>
#include <polyglue/status.hpp>

namespace polyglue {

// The C ABI carries a status as its numeric code, and C++ code sees the same value as a Status. A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
class StatusCode {
   public:
    static constexpr Status from(std::uint32_t code) noexcept {
        if (code > static_cast<std::uint32_t>(Status::MissingBinary)) {
            return Status::InternalError;
        }

        return static_cast<Status>(code);
    }

    static constexpr std::uint32_t code(Status status) noexcept {
        return static_cast<std::uint32_t>(status);
    }
};

}  // namespace polyglue

#endif
