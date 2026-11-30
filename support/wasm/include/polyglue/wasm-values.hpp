#ifndef POLYGLUE_WASM_VALUES_HPP
#define POLYGLUE_WASM_VALUES_HPP

#include <emscripten/heap.h>
#include <polyglue/abi.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace polyglue::wasm {

static_assert(sizeof(void*) == 4 && std::endian::native == std::endian::little);
static_assert(sizeof(polyglue_token) == 32 && offsetof(polyglue_token, context) == 16 && offsetof(polyglue_token, ticket) == 24);

inline bool valid(std::uint32_t offset, std::size_t size) noexcept {
    const auto memory = emscripten_get_heap_size();
    return offset != 0 && offset % alignof(std::uint64_t) == 0 && offset <= memory && size <= memory - offset;
}

inline bool read_token(std::uint32_t offset, polyglue_token& result) noexcept {
    if (!valid(offset, sizeof(result))) {
        return false;
    }

    std::memcpy(&result, reinterpret_cast<const void*>(offset), sizeof(result));
    return true;
}

inline void write_token(std::uint32_t offset, const polyglue_token& value) noexcept {
    std::memcpy(reinterpret_cast<void*>(offset), &value, sizeof(value));
}

template <std::size_t Size>
bool read(std::uint32_t offset, std::array<std::uint64_t, Size>& words) noexcept {
    if (!valid(offset, Size * sizeof(std::uint64_t))) {
        return false;
    }

    if constexpr (Size != 0) {
        std::memcpy(words.data(), reinterpret_cast<const void*>(offset), Size * sizeof(std::uint64_t));
    }

    return true;
}

template <std::size_t Size>
void write(std::uint32_t offset, const std::array<std::uint64_t, Size>& words) noexcept {
    if constexpr (Size != 0) {
        std::memcpy(reinterpret_cast<void*>(offset), words.data(), Size * sizeof(std::uint64_t));
    }
}

}  // namespace polyglue::wasm

#endif
