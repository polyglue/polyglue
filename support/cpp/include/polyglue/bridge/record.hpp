#ifndef POLYGLUE_BRIDGE_RECORD_HPP
#define POLYGLUE_BRIDGE_RECORD_HPP

#include <tuple>

namespace polyglue::bridge {

// The fields of a record in the order of the IDL.
template <auto... Fields>
struct Members {
    static constexpr auto fields = std::tuple(Fields...);
};

// What the bridge knows of one record. Generated code specializes it with its members.
template <typename T>
struct Record;

}  // namespace polyglue::bridge

#endif
