#ifndef POLYGLUE_TICKET_HPP
#define POLYGLUE_TICKET_HPP

#include <cstdint>
#include <memory>

#include "provider.hpp"

namespace polyglue {

struct Ticket {
    std::uint64_t context;
    std::shared_ptr<Provider> provider;
    bool one_shot = false;
    bool consumed = false;
};

}  // namespace polyglue

#endif
