#ifndef POLYGLUE_WIRE_HOST_CALLS_HPP
#define POLYGLUE_WIRE_HOST_CALLS_HPP

#include <polyglue/wire.h>

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/wire/host-identity.hpp>
#include <polyglue/wire/host-reference.hpp>
#include <utility>

namespace polyglue::wire {

// An implementation written in a language of the wire, whichever interface it stands for. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
class HostCalls : public detail::HostObject, public HostIdentity {
   public:
    HostCalls(const abi::WireHost& host, void* object) noexcept : storedReference(host, object) {}

    const abi::WireHost* hostFunctions() const noexcept final { return storedReference.host(); }
    void* hostObject() const noexcept final { return storedReference.object(); }

    // The language keeps an object whose owner was never made.
    void abandon() noexcept { storedReference.abandon(); }

    template <typename Method, typename... Arguments>
    typename Method::Result call(std::uint32_t method, const Arguments&... arguments) const {
        return storedReference.call<typename Method::Result>(Method::name, method, arguments...);
    }

    template <typename Method, typename... Arguments>
    void start(std::uint32_t method, Completion<typename Method::Result> completion, const Arguments&... arguments) const {
        storedReference.start<typename Method::Result>(Method::name, method, std::move(completion), nullptr, arguments...);
    }

   private:
    HostReference storedReference;
};

}  // namespace polyglue::wire

#endif
