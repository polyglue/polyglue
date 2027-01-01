#ifndef POLYGLUE_BRIDGE_ENUM_HPP
#define POLYGLUE_BRIDGE_ENUM_HPP

namespace polyglue::bridge {

// The values of an enum.
template <auto... Known>
struct Values {
    static constexpr bool contains(auto value) noexcept { return ((value == Known) || ...); }
};

// What the bridge knows of one enum. Generated code specializes it with its values.
template <typename T>
struct Enum;

}  // namespace polyglue::bridge

#endif
