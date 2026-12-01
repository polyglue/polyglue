#ifndef POLYGLUE_WEAK_TICKET_HPP
#define POLYGLUE_WEAK_TICKET_HPP

#include <cstdint>
#include <memory>

#include "provider.hpp"

namespace polyglue {

// A weak ticket names a provider without keeping it alive, so its upgrade succeeds only while some owner still holds the provider.
struct WeakTicket {
    std::uint64_t context;
    std::weak_ptr<Provider> provider;
};

}  // namespace polyglue

#endif
