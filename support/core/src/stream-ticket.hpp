#ifndef POLYGLUE_STREAM_TICKET_HPP
#define POLYGLUE_STREAM_TICKET_HPP

#include <memory>

#include "attachment.hpp"
#include "stream.hpp"
#include "ticket-kind.hpp"

namespace polyglue {

struct StreamTicket {
    TicketKind kind;
    std::shared_ptr<Stream> stream;
    std::shared_ptr<Attachment> holder{};

    // A host reads a stream through its subscription, and a source it never read is one that nobody else can.
    bool reads(const Attachment& host) const noexcept { return (kind == TicketKind::streamSubscription || kind == TicketKind::streamSource) && holder.get() == &host; }
};

}  // namespace polyglue

#endif
