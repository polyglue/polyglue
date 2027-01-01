#ifndef POLYGLUE_JNI_CLASS_HPP
#define POLYGLUE_JNI_CLASS_HPP

#include <array>
#include <polyglue/bridge/name.hpp>
#include <polyglue/jni/class-lookup.hpp>

namespace polyglue::jni {

// The name of a class of the JVM and the names of its members, in the order of the IDL.
template <bridge::Name Type, bridge::Name... Members>
struct Names {
    static constexpr const char* name = Type.text;
    static constexpr std::array<const char*, sizeof...(Members)> members{Members.text...};

    static const ClassLookup& type() {
        static const ClassLookup stored(Type.text);
        return stored;
    }
};

// What a language of the JVM knows of one type of the IDL. Generated code specializes it with its names, and with the types of its members where C++ cannot tell them, such as an array from a list.
template <typename T, typename Language>
struct Class;

// A type whose class another language of the JVM declares.
template <typename T, typename Owner>
struct Shared : Class<T, Owner> {
    using Language = Owner;
};

// The types that C++ has in common for two types of the JVM. A generated signature names them.

// An array of numbers or bools, which is a list otherwise.
template <typename T>
struct Array {};

// A list of uint8 numbers, which are bytes otherwise.
template <typename T>
struct List;

// A type parameter of a generic record, whose field holds any object.
template <typename T>
struct Erased;

}  // namespace polyglue::jni

#endif
