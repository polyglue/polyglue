#ifndef POLYGLUE_TRANSFER_TICKET_HPP
#define POLYGLUE_TRANSFER_TICKET_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"
#include "provider.hpp"

namespace polyglue {

// A pending transfer holds its own owner of the provider for one destination attachment. The source names the provider's attachment only to compare identities. Revocation drops the owner and the destination, so a closing attachment never waits for an unclaimed transfer, and the ticket stays until its holder abandons it.
struct TransferTicket {
    std::uint64_t context;
    std::shared_ptr<Provider> provider;
    std::uint64_t destination;
    const Attachment* source;
    std::shared_ptr<Attachment> target;
};

}  // namespace polyglue

#endif
