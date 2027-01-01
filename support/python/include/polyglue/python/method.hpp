#ifndef POLYGLUE_PYTHON_METHOD_HPP
#define POLYGLUE_PYTHON_METHOD_HPP

#include <polyglue/bridge/name.hpp>
#include <polyglue/python/function.hpp>
#include <polyglue/python/method-entry.hpp>

namespace polyglue::python {

// One method with its name and the names of its parameters in Python.
template <bridge::Name Member, typename Description, bridge::Name... Parameters>
struct Method {
    static MethodEntry entry() noexcept { return NativeFunction<Description, Parameters...>::entry(Member.text); }
};

// A method whose arguments or result Python converts as the types of the signature.
template <typename Description, typename Type>
struct Typed : Description {
    using Signature = Type;
};

}  // namespace polyglue::python

#endif
