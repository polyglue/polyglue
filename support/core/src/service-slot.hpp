#ifndef POLYGLUE_SERVICE_SLOT_HPP
#define POLYGLUE_SERVICE_SLOT_HPP

#include <memory>

#include "provider.hpp"
#include "service-key.hpp"

namespace polyglue {

// A slot records the contract of its interface from first use, so a later implementation with another contract is rejected.
struct ServiceSlot {
    ServiceKey key;
    std::shared_ptr<Provider> provider;
};

}  // namespace polyglue

#endif
