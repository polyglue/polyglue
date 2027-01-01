#ifndef POLYGLUE_BRIDGE_PIN_HPP
#define POLYGLUE_BRIDGE_PIN_HPP

#include <polyglue/abi.h>

#include <polyglue/bridge/interface-table.hpp>
#include <polyglue/runtime-call.hpp>

namespace polyglue::bridge {

// Keeps the implementation behind an owner in place during one call. It is refused once the language of the implementation closed.
template <typename Table>
class Pin {
   public:
    Pin(abi::Token owner, abi::ContractId contract) {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_provider_enter(owner, contract, sizeof(Table), &storedCall, runtime.details()));
    }

    ~Pin() { (void)polyglue_provider_leave(storedCall.pin, nullptr); }

    Pin(const Pin&) = delete;
    Pin& operator=(const Pin&) = delete;

    const Table& table() const noexcept { return *reinterpret_cast<const Table*>(storedCall.table); }
    void* cookie() const noexcept { return storedCall.cookie; }

   private:
    abi::ProviderCall storedCall{};
};

}  // namespace polyglue::bridge

#endif
