#ifndef POLYGLUE_UTF8_HPP
#define POLYGLUE_UTF8_HPP

#include <cstdint>
#include <span>

namespace polyglue {

bool valid_utf8(std::span<const std::uint8_t> input) noexcept;

}  // namespace polyglue

#endif
