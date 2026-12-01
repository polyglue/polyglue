#ifndef POLYGLUE_FUZZ_INPUT_HPP
#define POLYGLUE_FUZZ_INPUT_HPP

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace polyglue::fuzz {

// Splits a fuzz input into the values a target needs, returning zero once the input is used up, so every input maps to one deterministic case.
class FuzzInput {
   public:
    FuzzInput(const std::uint8_t* data, std::size_t size) noexcept : storedData(data), storedSize(size) {}

    std::uint8_t byte() noexcept {
        return storedOffset < storedSize ? storedData[storedOffset++] : 0;
    }

    std::uint32_t word() noexcept {
        std::uint32_t value = 0;

        for (int index = 0; index < 4; ++index) {
            value |= static_cast<std::uint32_t>(byte()) << (index * 8);
        }

        return value;
    }

    std::uint64_t wide() noexcept {
        return static_cast<std::uint64_t>(word()) | (static_cast<std::uint64_t>(word()) << 32);
    }

    const std::uint8_t* rest() const noexcept {
        return storedData + storedOffset;
    }

    std::size_t remaining() const noexcept {
        return storedSize - storedOffset;
    }

    const std::uint8_t* take(std::size_t size) noexcept {
        const auto* start = rest();
        storedOffset += size < remaining() ? size : remaining();
        return start;
    }

    static void require(bool condition, const char* message) {
        if (!condition) {
            std::fprintf(stderr, "Fuzz invariant failed: %s\n", message);
            std::abort();
        }
    }

   private:
    const std::uint8_t* storedData;
    std::size_t storedSize;
    std::size_t storedOffset = 0;
};

}  // namespace polyglue::fuzz

#endif
