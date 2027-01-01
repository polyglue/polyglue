#ifndef POLYGLUE_PYTHON_RAISED_HPP
#define POLYGLUE_PYTHON_RAISED_HPP

#include <Python.h>

#include <polyglue/python/ref.hpp>

namespace polyglue::python {

// Leaves the current native function because a Python exception is set. The function of the extension that Python called returns it to its caller.
class Raised {
   public:
    // Takes a new reference, or fails with the exception that Python set instead.
    static Ref require(PyObject* object) {
        if (object == nullptr) {
            throw Raised();
        }

        return Ref::steal(object);
    }

    static void check(bool succeeded) {
        if (!succeeded) {
            throw Raised();
        }
    }

    [[noreturn]] static void mismatch(const char* expected, PyObject* value) {
        PyErr_Format(PyExc_TypeError, "Expected %s, got %s", expected, Py_TYPE(value)->tp_name);
        throw Raised();
    }
};

}  // namespace polyglue::python

#endif
