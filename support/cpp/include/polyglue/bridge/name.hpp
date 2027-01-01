#ifndef POLYGLUE_BRIDGE_NAME_HPP
#define POLYGLUE_BRIDGE_NAME_HPP

#include <algorithm>
#include <cstddef>

namespace polyglue::bridge {

// A name of the IDL as a template argument.
template <std::size_t Size>
struct Name {
    char text[Size]{};

    consteval Name(const char (&value)[Size]) { std::copy_n(value, Size, text); }
};

}  // namespace polyglue::bridge

#endif
