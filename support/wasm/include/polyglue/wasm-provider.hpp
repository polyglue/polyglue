#ifndef POLYGLUE_WASM_PROVIDER_HPP
#define POLYGLUE_WASM_PROVIDER_HPP

#include <polyglue/error-details.h>

#include <cstdint>
#include <new>
#include <polyglue/wasm-byte-values.hpp>
#include <polyglue/wasm-values.hpp>
#include <span>
#include <string_view>

namespace polyglue::wasm {

class Provider {
   public:
    explicit Provider(std::uint32_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept;

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, polyglue_error_details** details, std::string_view operationName) const noexcept;

   private:
    std::uint32_t storedKey;
};

}  // namespace polyglue::wasm

#endif
