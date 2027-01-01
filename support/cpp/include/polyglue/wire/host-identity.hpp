#ifndef POLYGLUE_WIRE_HOST_IDENTITY_HPP
#define POLYGLUE_WIRE_HOST_IDENTITY_HPP

#include <polyglue/wire.h>

namespace polyglue::wire {

// Names the object of the language behind an implementation, so the language gets its own object back.
class HostIdentity {
   public:
    virtual ~HostIdentity() = default;
    virtual const abi::WireHost* hostFunctions() const noexcept = 0;
    virtual void* hostObject() const noexcept = 0;
};

}  // namespace polyglue::wire

#endif
