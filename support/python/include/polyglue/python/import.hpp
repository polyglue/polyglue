#ifndef POLYGLUE_PYTHON_IMPORT_HPP
#define POLYGLUE_PYTHON_IMPORT_HPP

#include <Python.h>

#include <polyglue/bridge/name.hpp>
#include <polyglue/python/raised.hpp>

namespace polyglue::python {

// A class or function of a Python module, which the first use imports. The extension belongs to the one main interpreter, so the reference lives as long as the process.
template <bridge::Name Module, bridge::Name Member>
class Import {
   public:
    static PyObject* get() {
        if (storedObject == nullptr) {
            const auto module = Raised::require(PyImport_ImportModule(Module.text));
            storedObject = Raised::require(PyObject_GetAttrString(module.get(), Member.text)).release();
        }

        return storedObject;
    }

    static bool describes(PyObject* value) {
        const auto matches = PyObject_IsInstance(value, get());
        Raised::check(matches >= 0);
        return matches == 1;
    }

   private:
    static inline PyObject* storedObject = nullptr;
};

}  // namespace polyglue::python

#endif
