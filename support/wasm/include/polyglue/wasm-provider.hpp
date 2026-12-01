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
    explicit Provider(std::uint32_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept;

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues = nullptr, detail::ByteValues* outputValues = nullptr) const noexcept;

   private:
    std::uint32_t storedKey;
};

}  // namespace polyglue::wasm

#endif
