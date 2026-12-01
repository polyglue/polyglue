#ifndef POLYGLUE_RUNTIME_VALUE_CAPTURE_HPP
#define POLYGLUE_RUNTIME_VALUE_CAPTURE_HPP

#include <polyglue/abi.h>
#include <polyglue/status.hpp>

#include <cstdint>
#include <span>

namespace polyglue {

using ValueCapture = Status (*)(const void*, std::span<std::uint8_t>) noexcept;

}

#endif
