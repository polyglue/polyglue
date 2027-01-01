#ifndef POLYGLUE_VALUE_SIDES_HPP
#define POLYGLUE_VALUE_SIDES_HPP

#include <polyglue/bridge.h>

#include <cstdint>

namespace polyglue {

// How the values of one operation or stream cross on each side. The code that reads a result and the code that writes it can be of two languages.
struct ValueSides {
    const abi::ValueType*& at(std::uint32_t side) noexcept { return side == abi::valueReader ? reader : writer; }

    const abi::ValueType* reader = nullptr;
    const abi::ValueType* writer = nullptr;
};

}  // namespace polyglue

#endif
