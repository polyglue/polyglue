#ifndef POLYGLUE_PYTHON_HOST_HPP
#define POLYGLUE_PYTHON_HOST_HPP

#include <Python.h>

#include <polyglue/python/host-calls.hpp>
#include <type_traits>

namespace polyglue::python {

// The base of the generated class that stands for a Python object that implements an interface. An interface with async methods or streams needs the event loop that runs them. It declares no function but its constructor, because a name of its own would hide a method of the IDL.
template <typename T, bool Loop = false>
class Host : public T, public HostCalls {
   public:
    using NeedsLoop = std::bool_constant<Loop>;

    Host(PyObject* object, PyObject* loop) : HostCalls(object, loop) {}
};

}  // namespace polyglue::python

#endif
