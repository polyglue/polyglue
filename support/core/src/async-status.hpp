#ifndef POLYGLUE_ASYNC_STATUS_HPP
#define POLYGLUE_ASYNC_STATUS_HPP

#include <polyglue/abi.h>

namespace polyglue {

inline bool valid_async_outcome(pg_status status) noexcept {
    return status <= PG_STATUS_LAST && status != PG_NOT_READY && status != PG_DRAIN_PENDING;
}

}  // namespace polyglue

#endif
