#ifndef POLYGLUE_PYTHON_METHOD_ENTRY_HPP
#define POLYGLUE_PYTHON_METHOD_ENTRY_HPP

#include <Python.h>

#include <polyglue/python/import.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <utility>

namespace polyglue::python {

// One native function of a generated module, as a method of the class that calls it or as a function of the module.
struct MethodEntry {
    PyMethodDef definition;
    bool instance;
    bool asynchronous;

    Ref function() {
        auto* owner = reinterpret_cast<PyTypeObject*>(NativeObject::Type::get());
        auto native = Raised::require(instance ? PyDescr_NewMethod(owner, &definition) : PyCFunction_New(&definition, nullptr));
        return asynchronous ? Raised::require(PyObject_CallMethod(Import<"polyglue_support.async_call", "AsyncCall">::get(), "function", "O", native.get())) : std::move(native);
    }
};

}  // namespace polyglue::python

#endif
