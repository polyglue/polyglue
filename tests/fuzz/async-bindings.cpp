#include <polyglue/abi.h>
#include <polyglue/bridge.h>

#include <cstddef>
#include <cstdint>

#include "fuzz-input.hpp"
#include "runtime-scope.hpp"

namespace polyglue::fuzz {

// Prepares async operations with bindings built from fuzzed tokens, contracts and table sizes against one real provider, so forged or mismatched descriptors fail with a typed status and only the exact binding passes.
class Async {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const auto choice = input.byte();
        const auto& real = provider();
        const auto control = (choice & 1) ? RuntimeScope::context() : forged(input);
        const auto owner = (choice & 2) ? real.owner : forged(input);
        const polyglue_contract_id contract = (choice & 4) ? real.contract : polyglue_contract_id{{static_cast<std::uint8_t>(input.byte())}};
        const auto tableSize = (choice & 8) ? real.tableSize : input.word();
        polyglue_payload arguments{};
        polyglue_token prepared{};
        const auto status = polyglue_async_prepare(control, owner, contract, tableSize, contract, enter, &arguments, &prepared, nullptr);
        FuzzInput::require(status <= POLYGLUE_STATUS_LAST, "a prepare gives a typed status");

        const auto exact = (choice & 15) == 15;

        if (exact) {
            FuzzInput::require(status == POLYGLUE_OK, "the exact binding is valid");
        }

        if (status == POLYGLUE_OK) {
            FuzzInput::require(owner.ticket == real.owner.ticket && contract.digest[0] == real.contract.digest[0], "only the real provider and contract pass");
            FuzzInput::require(polyglue_async_prepared_release(prepared, nullptr) == POLYGLUE_OK, "a prepared operation is released");
        }
    }

   private:
    struct Real {
        polyglue_token owner;
        polyglue_contract_id contract;
        std::uint32_t tableSize;
    };

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};

    static void POLYGLUE_CALL keep(void*) {}

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation*) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    static const Real& provider() {
        static const Real real = create();
        return real;
    }

    static Real create() {
        Real real{{}, {{91}}, sizeof(table)};
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, real.contract, &table, nullptr, keep, 0, nullptr};
        FuzzInput::require(polyglue_provider_create(RuntimeScope::context(), &descriptor, &real.owner, nullptr) == POLYGLUE_OK, "the real provider is created");
        return real;
    }

    static polyglue_token forged(FuzzInput& input) {
        polyglue_token token{};
        token.origin[0] = input.wide();
        token.origin[1] = input.wide();
        token.context = input.wide();
        token.ticket = input.wide();
        return token;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::Async::check(data, size);
    return 0;
}
