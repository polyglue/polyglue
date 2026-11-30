#ifndef POLYGLUE_REGISTRATION_TICKET_HPP
#define POLYGLUE_REGISTRATION_TICKET_HPP

#include <cstdint>
#include <memory>

#include "service-table.hpp"

namespace polyglue {

struct RegistrationTicket {
    std::uint64_t context;
    std::shared_ptr<ServiceTable> registry;
    std::uint64_t entry;
};

}  // namespace polyglue

#endif
