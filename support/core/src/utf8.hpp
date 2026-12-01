#ifndef POLYGLUE_UTF8_HPP
#define POLYGLUE_UTF8_HPP

#include <cstdint>
#include <span>

namespace polyglue {

class Utf8 {
   public:
    static bool valid(std::span<const std::uint8_t> input) noexcept;
};

}  // namespace polyglue

#endif
