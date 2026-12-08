#ifndef POLYGLUE_ASYNC_STATUS_HPP
#define POLYGLUE_ASYNC_STATUS_HPP

#include <polyglue/abi.h>

namespace polyglue {

class AsyncStatus {
   public:
    static bool validOutcome(abi::Status status) noexcept {
        return status <= Status::MissingBinary && status != Status::NotReady && status != Status::DrainPending;
    }
};

}  // namespace polyglue

#endif
