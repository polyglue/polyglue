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
};

}  // namespace polyglue

#endif
