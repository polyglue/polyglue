#ifndef POLYGLUE_TICKET_KIND_HPP
#define POLYGLUE_TICKET_KIND_HPP

#include <cstdint>

namespace polyglue {

enum class TicketKind : std::uint64_t {
    context = 1,
    provider = 2,
    invocation = 3,
    prepared = 4,
    operation = 5,
    completion = 6,
    execution = 7,
    delivery = 8,
    cancelSource = 9,
    cancelToken = 10,
    cancelObserver = 11,
    value = 12,
    contextReference = 13,
    attachment = 14,
    lease = 15,
    streamSource = 16,
    streamProducer = 17,
    streamSubscription = 18,
    data = 19,
    service = 20,
    serviceObservation = 21,
    weakProvider = 22,
    transfer = 23,
};

}  // namespace polyglue

#endif
