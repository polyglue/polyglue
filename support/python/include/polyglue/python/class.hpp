#ifndef POLYGLUE_PYTHON_CLASS_HPP
#define POLYGLUE_PYTHON_CLASS_HPP

#include <Python.h>

#include <array>
#include <cstddef>
#include <polyglue/bridge/name.hpp>
#include <polyglue/python/import.hpp>

namespace polyglue::python {

// What Python calls a C++ type. Generated code specializes it for each enum, record and variant of the IDL and for each type an adapter of the app converts.
template <typename T>
struct Class;

// The names of the members follow the order of the IDL.
template <bridge::Name Module, bridge::Name Member, bridge::Name... Fields>
struct Dataclass : Import<Module, Member> {
    static constexpr const char* name = Member.text;
    static constexpr std::array<const char*, sizeof...(Fields)> fields{Fields.text...};
};

template <bridge::Name Module, bridge::Name Member>
struct Enumeration : Import<Module, Member> {
    static constexpr const char* name = Member.text;
};

// Each case of a variant is a class of its own.
template <bridge::Name Module, bridge::Name Member, bridge::Name... Cases>
struct Union {
    static constexpr const char* name = Member.text;

    template <std::size_t Index>
    static PyObject* type() {
        return types[Index]();
    }

   private:
    static constexpr std::array<PyObject* (*)(), sizeof...(Cases)> types{Import<Module, Cases>::get...};
};

}  // namespace polyglue::python

#endif
