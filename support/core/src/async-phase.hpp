#ifndef POLYGLUE_ASYNC_PHASE_HPP
#define POLYGLUE_ASYNC_PHASE_HPP

namespace polyglue {

enum class AsyncPhase {
    prepared,
    revoked,
    used,
    accepted,
};

}

#endif
