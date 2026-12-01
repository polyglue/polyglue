#ifndef POLYGLUE_ASYNC_STATUS_HPP
#define POLYGLUE_ASYNC_STATUS_HPP

#include <polyglue/abi.h>
#include <polyglue/status-code.hpp>

namespace polyglue {

class AsyncStatus {
   public:
    static bool validOutcome(std::uint32_t code) noexcept {
        return code <= StatusCode::code(Status::DeadlineExceeded) && code != StatusCode::code(Status::NotReady) && code != StatusCode::code(Status::DrainPending);
    }
};

}  // namespace polyglue

#endif
