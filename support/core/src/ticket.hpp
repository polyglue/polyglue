#ifndef POLYGLUE_TICKET_HPP
#define POLYGLUE_TICKET_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"
#include "provider.hpp"
#include "resource-reservation.hpp"

namespace polyglue {

struct Ticket {
    std::uint64_t context;
    std::shared_ptr<Provider> provider;
    bool oneShot = false;
    bool consumed = false;
    // A lease or a pinned call counts as one access while its ticket lives. The provider keeps the context of the budget alive.
    ResourceReservation access{};
    // The attachment of the host that keeps this ticket. Its close ends every use of the ticket except its release.
    std::shared_ptr<Attachment> holder{};
};

}  // namespace polyglue

#endif
