#ifndef POLYGLUE_WIRE_IDENTITY_HPP
#define POLYGLUE_WIRE_IDENTITY_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/failure.hpp>
#include <polyglue/object.hpp>
#include <polyglue/status.hpp>
#include <polyglue/wire/host-identity.hpp>

namespace polyglue::wire {

// The host and the object behind an owner, as two addresses that are 0 when no language of the wire implements it.
struct Identity {
    std::uint64_t host = 0;
    std::uint64_t object = 0;

    template <typename T>
    static Identity of(abi::Token owner) {
        const auto implementation = detail::Object<T>::implementation(owner);
        const auto* identity = dynamic_cast<const HostIdentity*>(implementation.get());
        return identity == nullptr ? Identity{} : Identity{reinterpret_cast<std::uintptr_t>(identity->hostFunctions()), reinterpret_cast<std::uintptr_t>(identity->hostObject())};
    }

    template <typename T>
    static abi::Status find(const abi::Token* owner, std::uint64_t* identity) noexcept {
        if (owner == nullptr || identity == nullptr) {
            return Status::InvalidArgument;
        }

        try {
            const auto found = of<T>(*owner);
            identity[0] = found.host;
            identity[1] = found.object;
            return Status::Ok;
        } catch (...) {
            return detail::Failure::current("", "call").status();
        }
    }
};

}  // namespace polyglue::wire

#endif
