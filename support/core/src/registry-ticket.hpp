#ifndef POLYGLUE_REGISTRY_TICKET_HPP
#define POLYGLUE_REGISTRY_TICKET_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"
#include "service-table.hpp"

namespace polyglue {

// A registry handle records the attachment that owns the registrations made through it.
struct RegistryTicket {
    std::uint64_t context;
    std::shared_ptr<ServiceTable> registry;
    std::shared_ptr<Attachment> owner;
};

}  // namespace polyglue

#endif
