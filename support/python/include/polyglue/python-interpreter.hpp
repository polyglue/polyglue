#ifndef POLYGLUE_PYTHON_INTERPRETER_HPP
#define POLYGLUE_PYTHON_INTERPRETER_HPP

#include <Python.h>

#include <atomic>
#include <polyglue/python-ref.hpp>

namespace polyglue::python {

// Python runs its atexit callbacks before it starts to finalize, so the extension marks the interpreter as stopping there and native threads stop entering Python before finalization begins. The same public API exists on every supported Python version.
class Interpreter {
   public:
    static bool running() noexcept {
        return Py_IsInitialized() != 0 && !Interpreter::stopping().load(std::memory_order_acquire);
    }

    // Registers the stopping callback with atexit when the extension module is created, and reports failure like any other module initialization error.
    static bool watch() noexcept {
        const auto atexit = Ref::steal(PyImport_ImportModule("atexit"));

        if (!atexit) {
            return false;
        }

        const auto callback = Ref::steal(PyCFunction_New(&Interpreter::method, nullptr));

        if (!callback) {
            return false;
        }

        const auto registered = Ref::steal(PyObject_CallMethod(atexit.get(), "register", "O", callback.get()));
        return static_cast<bool>(registered);
    }

   private:
    static std::atomic<bool>& stopping() noexcept {
        static std::atomic<bool> flag{false};
        return flag;
    }

    static PyObject* stop(PyObject*, PyObject*) noexcept {
        Interpreter::stopping().store(true, std::memory_order_release);
        Py_RETURN_NONE;
    }

    static inline PyMethodDef method = {"polyglue_interpreter_stopping", Interpreter::stop, METH_NOARGS, nullptr};
};

}  // namespace polyglue::python

#endif
