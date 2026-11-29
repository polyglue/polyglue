#ifndef POLYGLUE_TICKET_KIND_HPP
#define POLYGLUE_TICKET_KIND_HPP

#include <cstdint>

namespace polyglue {

enum class TicketKind : std::uint64_t {
    context = 1,
    provider = 2,
    invocation = 3,
};

}  // namespace polyglue

#endif
