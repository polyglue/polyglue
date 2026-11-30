#ifndef POLYGLUE_ASYNC_STATUS_HPP
#define POLYGLUE_ASYNC_STATUS_HPP

#include <polyglue/abi.h>

namespace polyglue {

inline bool valid_async_outcome(polyglue_status status) noexcept {
    return status <= POLYGLUE_STATUS_LAST && status != POLYGLUE_NOT_READY && status != POLYGLUE_DRAIN_PENDING;
}

}  // namespace polyglue

#endif
