#pragma once

namespace polyglue::objc {

// What Objective-C knows of a type of the IDL: its class, its properties and how to make one. Generated code specializes it.
template <typename T>
struct Bridged;

// Names a list of bytes, which is no block of bytes in Objective-C but has the same C++ type.
template <typename T>
struct List;

}  // namespace polyglue::objc
