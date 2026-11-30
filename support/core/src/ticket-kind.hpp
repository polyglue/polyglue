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
    cancel_source = 9,
    cancel_token = 10,
    cancel_observer = 11,
    value = 12,
    context_reference = 13,
    attachment = 14,
    lease = 15,
    stream_source = 16,
    stream_producer = 17,
    stream_subscription = 18,
    data = 19,
    registry = 20,
    registration = 21,
    service = 22,
    default_selection = 23,
};

}  // namespace polyglue

#endif
