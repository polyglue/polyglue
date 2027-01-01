#ifndef POLYGLUE_PYTHON_GIL_HPP
#define POLYGLUE_PYTHON_GIL_HPP

#include <Python.h>

namespace polyglue::python {

// Holds the interpreter lock of the main interpreter on the calling thread, which may be a thread Python never created.
class Gil {
   public:
    Gil() noexcept : storedState(PyGILState_Ensure()) {}

    Gil(const Gil&) = delete;
    Gil& operator=(const Gil&) = delete;

    ~Gil() {
        PyGILState_Release(storedState);
    }

   private:
    PyGILState_STATE storedState;
};

}  // namespace polyglue::python

#endif
