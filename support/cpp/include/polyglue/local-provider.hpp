#ifndef POLYGLUE_LOCAL_PROVIDER_HPP
#define POLYGLUE_LOCAL_PROVIDER_HPP

#include <polyglue/service.h>

#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/type-contract.hpp>

namespace polyglue::detail {

// The one provider that runs the async calls without an object of another language, such as the static ones. It lives as long as the process.
class LocalProvider {
   public:
    static constexpr abi::ContractId contract = TypeContract<LocalProvider>::value;

    static abi::Token owner() {
        static const abi::Token provider = create();
        return provider;
    }

   private:
    static void POLYGLUE_CALL release(void*) noexcept {}

    static abi::Token create() {
        static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, LocalProvider::release, 0, nullptr};
        abi::Token owner{};
        RuntimeCall runtime;
        runtime.require(polyglue_provider_create(Runtime::context(), &descriptor, &owner, runtime.details()));
        return owner;
    }
};

}  // namespace polyglue::detail

#endif
