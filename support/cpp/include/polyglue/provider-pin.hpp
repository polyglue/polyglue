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
    static_assert(std::is_same_v<decltype(Table::header), pg_abi_header>);
    static_assert(offsetof(Table, header) == 0);
    static_assert(sizeof(Table) <= std::numeric_limits<std::uint32_t>::max());

   public:
    ProviderPin(pg_token owner, pg_contract_id contract) noexcept
        : status_(pg_provider_enter(owner, contract, sizeof(Table), &call_)) {}

    ~ProviderPin() {
        if (status_ == PG_OK && pg_provider_leave(call_.pin) != PG_OK) {
            std::terminate();
        }
    }

    ProviderPin(const ProviderPin&) = delete;
    ProviderPin& operator=(const ProviderPin&) = delete;

    pg_status status() const noexcept { return status_; }
    const Table* table() const noexcept { return reinterpret_cast<const Table*>(call_.table); }
    void* cookie() const noexcept { return call_.cookie; }

   private:
    pg_provider_call call_{};
    pg_status status_;
};

}  // namespace polyglue

#endif
