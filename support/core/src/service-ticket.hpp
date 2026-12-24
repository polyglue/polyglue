#ifndef POLYGLUE_SERVICE_TICKET_HPP
#define POLYGLUE_SERVICE_TICKET_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"
#include "service-key.hpp"

namespace polyglue {

// A service reference resolves the current implementation of its slot each time a call is admitted.
struct ServiceTicket {
    std::uint64_t context;
    ServiceKey key;
    std::shared_ptr<Attachment> holder{};
};

}  // namespace polyglue

#endif
