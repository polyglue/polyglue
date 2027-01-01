#ifndef POLYGLUE_FLAGS_HPP
#define POLYGLUE_FLAGS_HPP

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue {

// The base of a flags type: a set of the bits of its mask, with the operators of a bit set.
template <typename T, std::uint32_t Mask>
class Flags {
   public:
    static constexpr T fromBits(std::uint32_t bits) {
        if ((bits & ~Mask) != 0) {
            throw RuntimeError(Status::InvalidArgument);
        }

        return make(bits);
    }

    constexpr std::uint32_t bits() const noexcept { return storedBits; }

    friend constexpr bool operator==(T left, T right) noexcept { return left.bits() == right.bits(); }
    friend constexpr T operator|(T left, T right) noexcept { return make(left.bits() | right.bits()); }
    friend constexpr T operator&(T left, T right) noexcept { return make(left.bits() & right.bits()); }
    friend constexpr T operator^(T left, T right) noexcept { return make(left.bits() ^ right.bits()); }
    friend constexpr T operator~(T value) noexcept { return make(~value.bits() & Mask); }

   private:
    static constexpr T make(std::uint32_t bits) noexcept {
        T value;
        static_cast<Flags&>(value).storedBits = bits;
        return value;
    }

    std::uint32_t storedBits = 0;
};

}  // namespace polyglue

#endif
