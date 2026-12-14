#ifndef POLYGLUE_WASM_VALUES_HPP
#define POLYGLUE_WASM_VALUES_HPP

#include <emscripten/heap.h>
#include <polyglue/abi.h>
#include <polyglue/value.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace polyglue::wasm {

static_assert(sizeof(void*) == 4 && std::endian::native == std::endian::little);
static_assert(sizeof(abi::Token) == 32 && offsetof(abi::Token, context) == 16 && offsetof(abi::Token, ticket) == 24);

// Linear memory offsets come from JavaScript, so every read and write checks its bounds against the current heap first.
class Values {
   public:
    static bool valid(std::uint32_t offset, std::size_t size) noexcept {
        const auto memory = emscripten_get_heap_size();
        return offset != 0 && offset % alignof(std::uint64_t) == 0 && offset <= memory && size <= memory - offset;
    }

    // A byte range has no alignment, and an empty range may start anywhere.
    static bool validBytes(std::uint32_t offset, std::uint64_t size) noexcept {
        const auto memory = emscripten_get_heap_size();
        return size == 0 || (offset != 0 && offset <= memory && size <= memory - offset);
    }

    static bool readToken(std::uint32_t offset, abi::Token& result) noexcept {
        if (!valid(offset, sizeof(result))) {
            return false;
        }

        std::memcpy(&result, reinterpret_cast<const void*>(offset), sizeof(result));
        return true;
    }

    static void writeToken(std::uint32_t offset, const abi::Token& value) noexcept {
        std::memcpy(reinterpret_cast<void*>(offset), &value, sizeof(value));
    }

    template <std::size_t Size>
    static bool read(std::uint32_t offset, std::array<std::uint64_t, Size>& words) noexcept {
        if (!valid(offset, Size * sizeof(std::uint64_t))) {
            return false;
        }

        if constexpr (Size != 0) {
            std::memcpy(words.data(), reinterpret_cast<const void*>(offset), Size * sizeof(std::uint64_t));
        }

        return true;
    }

    template <std::size_t Size>
    static void write(std::uint32_t offset, const std::array<std::uint64_t, Size>& words) noexcept {
        if constexpr (Size != 0) {
            std::memcpy(reinterpret_cast<void*>(offset), words.data(), Size * sizeof(std::uint64_t));
        }
    }

    static void writeView(std::uint32_t output, abi::BytesView view) noexcept {
        const std::uint32_t descriptor[] = {static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(view.data)), static_cast<std::uint32_t>(view.size)};
        std::memcpy(reinterpret_cast<void*>(output), descriptor, sizeof(descriptor));
    }
};

}  // namespace polyglue::wasm

#endif
