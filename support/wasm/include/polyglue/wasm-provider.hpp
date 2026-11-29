#ifndef POLYGLUE_WASM_PROVIDER_HPP
#define POLYGLUE_WASM_PROVIDER_HPP

#include <cstdint>
#include <new>
#include <polyglue/wasm-byte-values.hpp>
#include <polyglue/wasm-values.hpp>
#include <span>

namespace polyglue::wasm {

class Provider {
   public:
    explicit Provider(std::uint32_t key) noexcept : key_(key) {}

    static void PG_CALL destroy(void* cookie) noexcept;

    pg_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* input_values = nullptr, ByteValues* output_values = nullptr) const noexcept;

   private:
    std::uint32_t key_;
};

template <typename Table, typename Bind>
pg_status bind(std::uint32_t context, std::uint32_t key, std::uint32_t output, const Table& table, Bind attach) noexcept {
    pg_token control{};

    if (key == 0 || !valid(output, sizeof(pg_token)) || !read_token(context, control)) {
        return PG_INVALID_ARGUMENT;
    }

    auto* provider = new (std::nothrow) Provider(key);

    if (provider == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    pg_token owner{};
    const auto status = attach(control, &table, provider, Provider::destroy, &owner);

    if (status != PG_OK) {
        delete provider;
        return status;
    }

    write_token(output, owner);
    return PG_OK;
}

inline pg_status retain(std::uint32_t owner, std::uint32_t output, pg_contract_id contract, std::uint32_t table_size) noexcept {
    pg_token token{};

    if (!valid(output, sizeof(pg_token)) || !read_token(owner, token)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_provider_call call{};
    const auto entered = pg_provider_enter(token, contract, table_size, &call);

    if (entered != PG_OK) {
        return entered;
    }

    const auto left = pg_provider_leave(call.pin);

    if (left != PG_OK) {
        return left;
    }

    pg_token retained{};
    const auto status = pg_provider_retain(token, &retained);

    if (status == PG_OK) {
        write_token(output, retained);
    }

    return status;
}

}  // namespace polyglue::wasm

#endif
