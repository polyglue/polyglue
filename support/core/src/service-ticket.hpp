#ifndef POLYGLUE_SERVICE_TICKET_HPP
#define POLYGLUE_SERVICE_TICKET_HPP

#include <cstdint>
#include <memory>

#include "service-key.hpp"
#include "service-table.hpp"

namespace polyglue {

// A dynamic service reference resolves the active provider of its key each time a call is admitted.
struct ServiceTicket {
    std::uint64_t context;
    std::shared_ptr<ServiceTable> registry;
    ServiceKey key;
};

}  // namespace polyglue

#endif
