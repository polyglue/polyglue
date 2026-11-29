#ifndef POLYGLUE_FLOAT_WORD_HPP
#define POLYGLUE_FLOAT_WORD_HPP

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace polyglue {

template <typename Float>
using FloatWord = std::conditional_t<std::is_same_v<Float, float>, std::uint32_t, std::uint64_t>;

template <typename Float>
std::uint64_t encode_float(Float value) noexcept {
    static_assert(std::numeric_limits<Float>::is_iec559);
    return std::bit_cast<FloatWord<Float>>(value);
}

template <typename Float>
Float decode_float(std::uint64_t word) noexcept {
    static_assert(std::numeric_limits<Float>::is_iec559);
    return std::bit_cast<Float>(static_cast<FloatWord<Float>>(word));
}

template <typename Float>
std::uint64_t comparable_float(Float value) noexcept {
    if (std::isnan(value)) {
        return encode_float(std::numeric_limits<Float>::quiet_NaN());
    }

    return encode_float(value);
}

}  // namespace polyglue

#endif
