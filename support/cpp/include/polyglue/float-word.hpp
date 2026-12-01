#ifndef POLYGLUE_FLOAT_WORD_HPP
#define POLYGLUE_FLOAT_WORD_HPP

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace polyglue {

// A float crosses as the bits of its IEEE 754 word, and every NaN compares as the quiet NaN.
class FloatWord {
   public:
    template <typename Float>
    using Bits = std::conditional_t<std::is_same_v<Float, float>, std::uint32_t, std::uint64_t>;

    template <typename Float>
    static std::uint64_t encode(Float value) noexcept {
        static_assert(std::numeric_limits<Float>::is_iec559);
        return std::bit_cast<Bits<Float>>(value);
    }

    template <typename Float>
    static Float decode(std::uint64_t word) noexcept {
        static_assert(std::numeric_limits<Float>::is_iec559);
        return std::bit_cast<Float>(static_cast<Bits<Float>>(word));
    }

    template <typename Float>
    static std::uint64_t comparable(Float value) noexcept {
        if (std::isnan(value)) {
            return encode(std::numeric_limits<Float>::quiet_NaN());
        }

        return encode(value);
    }
};

}  // namespace polyglue

#endif
