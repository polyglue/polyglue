#ifndef POLYGLUE_CANCELLATION_TICKET_HPP
#define POLYGLUE_CANCELLATION_TICKET_HPP

#include "cancellation-state.hpp"

namespace polyglue {

struct CancellationTicket {
    std::uint64_t context;
    std::shared_ptr<CancellationState> state;
    std::shared_ptr<CancellationObserver> observer;
};

}  // namespace polyglue

#endif
