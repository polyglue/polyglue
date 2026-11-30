#ifndef POLYGLUE_REGISTRATION_POLICY_HPP
#define POLYGLUE_REGISTRATION_POLICY_HPP

#include <polyglue/registry.h>

#include <cstdint>

namespace polyglue {

enum class RegistrationPolicy : std::uint32_t {
    Reject = POLYGLUE_REGISTRATION_REJECT,
    Replace = POLYGLUE_REGISTRATION_REPLACE,
    ScopedOverride = POLYGLUE_REGISTRATION_SCOPED_OVERRIDE,
};

}  // namespace polyglue

#endif
