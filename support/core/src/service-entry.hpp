#ifndef POLYGLUE_SERVICE_ENTRY_HPP
#define POLYGLUE_SERVICE_ENTRY_HPP

#include <cstdint>
#include <memory>

#include "attachment.hpp"
#include "provider.hpp"

namespace polyglue {

// An entry owns its provider, and the registering attachment owns the entry.
struct ServiceEntry {
    std::uint64_t id = 0;
    std::shared_ptr<Provider> provider;
    std::shared_ptr<Attachment> owner;
};

}  // namespace polyglue

#endif
