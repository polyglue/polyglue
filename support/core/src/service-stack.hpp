#ifndef POLYGLUE_SERVICE_STACK_HPP
#define POLYGLUE_SERVICE_STACK_HPP

#include <vector>

#include "service-entry.hpp"
#include "service-key.hpp"

namespace polyglue {

// The last entry is the active provider, and the entries below it are hidden scoped overrides.
struct ServiceStack {
    ServiceKey key;
    std::vector<ServiceEntry> entries;
};

}  // namespace polyglue

#endif
