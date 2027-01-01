#ifndef POLYGLUE_PYTHON_GLOBAL_HPP
#define POLYGLUE_PYTHON_GLOBAL_HPP

#include <Python.h>

#include <polyglue/python/gil.hpp>
#include <polyglue/python/interpreter.hpp>
#include <polyglue/python/ref.hpp>
#include <utility>

namespace polyglue::python {

// A Python reference that native code keeps and any thread may drop. It leaks when Python already stops.
class Global {
   public:
    explicit Global(PyObject* object) noexcept : storedObject(Ref::borrow(object)) {}

    Global(Global&& other) noexcept = default;
    Global& operator=(Global&&) = delete;

    ~Global() {
        if (!storedObject) {
            return;
        }

        if (!Interpreter::running()) {
            (void)storedObject.release();
            return;
        }

        const Gil gil;
        storedObject = Ref();
    }

    PyObject* get() const noexcept { return storedObject.get(); }

   private:
    Ref storedObject;
};

}  // namespace polyglue::python

#endif
