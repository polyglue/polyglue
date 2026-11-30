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
    explicit Provider(std::uint32_t key) noexcept : stored_key(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept;

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* input_values = nullptr, ByteValues* output_values = nullptr) const noexcept;

   private:
    std::uint32_t stored_key;
};

template <typename Table, typename Bind>
polyglue_status bind(std::uint32_t context, std::uint32_t key, std::uint32_t output, const Table& table, Bind attach) noexcept {
    polyglue_token control{};

    if (key == 0 || !valid(output, sizeof(polyglue_token)) || !read_token(context, control)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* provider = new (std::nothrow) Provider(key);

    if (provider == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_token owner{};
    const auto status = attach(control, &table, provider, Provider::destroy, &owner);

    if (status != POLYGLUE_OK) {
        delete provider;
        return status;
    }

    write_token(output, owner);
    return POLYGLUE_OK;
}

inline polyglue_status retain(std::uint32_t owner, std::uint32_t output, polyglue_contract_id contract, std::uint32_t table_size) noexcept {
    polyglue_token token{};

    if (!valid(output, sizeof(polyglue_token)) || !read_token(owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_provider_call call{};
    const auto entered = polyglue_provider_enter(token, contract, table_size, &call);

    if (entered != POLYGLUE_OK) {
        return entered;
    }

    const auto left = polyglue_provider_leave(call.pin);

    if (left != POLYGLUE_OK) {
        return left;
    }

    polyglue_token retained{};
    const auto status = polyglue_provider_retain(token, &retained);

    if (status == POLYGLUE_OK) {
        write_token(output, retained);
    }

    return status;
}

}  // namespace polyglue::wasm

#endif
