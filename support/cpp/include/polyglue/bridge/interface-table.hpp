#ifndef POLYGLUE_BRIDGE_INTERFACE_TABLE_HPP
#define POLYGLUE_BRIDGE_INTERFACE_TABLE_HPP

#include <polyglue/abi.h>

#include <memory>
#include <polyglue/owner.hpp>

namespace polyglue::bridge {

// What the bridge knows of one interface: its name in the IDL, its contract, the interface it extends, its proxy and its methods. Generated code specializes it.
template <typename T>
struct Interface;

// How the runtime reaches the object behind a provider as one of its interfaces.
template <typename T>
struct InterfaceTable {
    abi::AbiHeader header;
    std::shared_ptr<T> (*open)(void* cookie);
    // A proxy of the most derived interface of the object, so a dynamic cast reaches every interface it has.
    std::shared_ptr<T> (*proxy)(detail::Owner owner, abi::Token attachment);
};

}  // namespace polyglue::bridge

#endif
