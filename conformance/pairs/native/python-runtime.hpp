#ifndef CONFORMANCE_PAIRS_PYTHON_RUNTIME_HPP
#define CONFORMANCE_PAIRS_PYTHON_RUNTIME_HPP

#include <Python.h>

#include <polyglue/python/gil.hpp>
#include <polyglue/python/ref.hpp>
#include <stdexcept>
#include <string>

PyMODINIT_FUNC PyInit_pairs();

namespace conformance::pairs {

// Runs CPython inside the process of the other hosts. PYTHONHOME and PYTHONPATH name its standard library and the folders of the host.
class PythonRuntime {
   public:
    // Calls one action of the Python host with the name of a host and returns whether it is done. The first call starts CPython, and Python prints the traceback of a failure.
    static bool run(const std::string& action, const std::string& other) {
        static const bool started = start();
        const polyglue::python::Gil gil;
        const auto module = polyglue::python::Ref::steal(started ? PyImport_ImportModule("python_host") : nullptr);
        const auto type = polyglue::python::Ref::steal(module ? PyObject_GetAttrString(module.get(), "PythonHost") : nullptr);
        const auto done = polyglue::python::Ref::steal(type ? PyObject_CallMethod(type.get(), action.c_str(), "s", other.c_str()) : nullptr);

        if (!done) {
            PyErr_Print();
            throw std::runtime_error("The Python host failed in " + action + " with " + other);
        }

        return done.get() == Py_True;
    }

   private:
    // The app binary is already in the process, so the interpreter finds its extension module here instead of in a file.
    static bool start() {
        // A built-in module named pairs would hide the generated package, so the binary registers inside the support package.
        if (PyImport_AppendInittab("polyglue_support.pairs", PyInit_pairs) != 0) {
            throw std::runtime_error("Python could not register the app binary");
        }

        Py_InitializeEx(0);
        // Every later call takes the interpreter lock on its own thread.
        PyEval_SaveThread();
        return true;
    }
};

}  // namespace conformance::pairs

#endif
