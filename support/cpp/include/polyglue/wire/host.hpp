#ifndef POLYGLUE_WIRE_HOST_HPP
#define POLYGLUE_WIRE_HOST_HPP

#include <polyglue/wire.h>

#include <polyglue/wire/host-calls.hpp>

namespace polyglue::wire {

// The base of the generated class that stands for an object of the language that implements an interface. It declares nothing but its constructor, because a name of its own would hide a method of the IDL.
template <typename T>
class Host : public T, public HostCalls {
   public:
    Host(const abi::WireHost& host, void* object) noexcept : HostCalls(host, object) {}
};

}  // namespace polyglue::wire

#endif
