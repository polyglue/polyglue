#ifndef POLYGLUE_LOOKUP_MODE_HPP
#define POLYGLUE_LOOKUP_MODE_HPP

#include <polyglue/registry.h>

#include <cstdint>

namespace polyglue {

enum class LookupMode : std::uint32_t {
    Fixed = POLYGLUE_LOOKUP_FIXED,
    Dynamic = POLYGLUE_LOOKUP_DYNAMIC,
};

}  // namespace polyglue

#endif
