#ifndef POLYGLUE_PROVIDER_PIN_HPP
#define POLYGLUE_PROVIDER_PIN_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <type_traits>

namespace polyglue {

template <typename Table>
class ProviderPin {
    static_assert(std::is_standard_layout_v<Table>);
    static_assert(std::is_same_v<decltype(Table::header), polyglue_abi_header>);
    static_assert(offsetof(Table, header) == 0);
    static_assert(sizeof(Table) <= std::numeric_limits<std::uint32_t>::max());

   public:
    ProviderPin(polyglue_token owner, polyglue_contract_id contract) noexcept
        : stored_status(polyglue_provider_enter(owner, contract, sizeof(Table), &stored_call)) {}

    ~ProviderPin() {
        if (stored_status == POLYGLUE_OK && polyglue_provider_leave(stored_call.pin) != POLYGLUE_OK) {
            std::terminate();
        }
    }

    ProviderPin(const ProviderPin&) = delete;
    ProviderPin& operator=(const ProviderPin&) = delete;

    polyglue_status status() const noexcept { return stored_status; }
    const Table* table() const noexcept { return reinterpret_cast<const Table*>(stored_call.table); }
    void* cookie() const noexcept { return stored_call.cookie; }

   private:
    polyglue_provider_call stored_call{};
    polyglue_status stored_status;
};

}  // namespace polyglue

#endif
