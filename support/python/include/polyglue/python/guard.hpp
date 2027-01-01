#ifndef POLYGLUE_PYTHON_GUARD_HPP
#define POLYGLUE_PYTHON_GUARD_HPP

#include <Python.h>

#include <polyglue/failure.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>

namespace polyglue::python {

// Runs the body of a native function, whose failure becomes a Python exception.
class Guard {
   public:
    template <typename Body>
    static PyObject* run(const char* operation, Body body) noexcept {
        try {
            return body().release();
        } catch (const Raised&) {
            return nullptr;
        } catch (...) {
            Error::raise(detail::Failure::current(operation, "call"));
            return nullptr;
        }
    }
};

}  // namespace polyglue::python

#endif
