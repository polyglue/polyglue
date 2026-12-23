#ifndef CONFORMANCE_PAIRS_PYTHON_RUNTIME_HPP
#define CONFORMANCE_PAIRS_PYTHON_RUNTIME_HPP

#include <Python.h>

#include <polyglue/python-gil.hpp>
#include <polyglue/python-ref.hpp>
#include <stdexcept>
#include <string>

PyMODINIT_FUNC PyInit_pairs_native();

namespace conformance::pairs {

// Runs CPython inside the process of the other hosts. PYTHONHOME and PYTHONPATH name its standard library and the folders of the host.
class PythonRuntime {
   public:
    // The app binary is already in the process, so the interpreter finds its extension module here instead of in a file.
    static void start() {
        if (PyImport_AppendInittab("pairs_native", PyInit_pairs_native) != 0) {
            throw std::runtime_error("Python could not register the app binary");
        }

        Py_InitializeEx(0);
        // Every later call takes the interpreter lock on its own thread.
        PyEval_SaveThread();
    }

    // Calls one function of the Python host with the name of a host and returns whether it is done. Python prints the traceback of a failure.
    static bool call(const char* function, const std::string& host) {
        const polyglue::python::Gil gil;
        const auto module = polyglue::python::Ref::steal(PyImport_ImportModule("python_host"));
        const auto type = polyglue::python::Ref::steal(module ? PyObject_GetAttrString(module.get(), "PythonHost") : nullptr);
        const auto done = polyglue::python::Ref::steal(type ? PyObject_CallMethod(type.get(), function, "s", host.c_str()) : nullptr);

        if (!done) {
            PyErr_Print();
            throw std::runtime_error(std::string("The Python host failed in ") + function + " with " + host);
        }

        return done.get() == Py_True;
    }

    static void expect(const char* function, const std::string& host) {
        if (!call(function, host)) {
            throw std::runtime_error(std::string("The Python host did not finish ") + function + " with " + host);
        }
    }
};

}  // namespace conformance::pairs

#endif
