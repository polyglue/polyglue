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
    value = 9,
    contextReference = 10,
    attachment = 11,
    lease = 12,
    streamSource = 13,
    streamProducer = 14,
    streamSubscription = 15,
    data = 16,
    service = 17,
    weakProvider = 18,
};

}  // namespace polyglue

#endif
