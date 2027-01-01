#ifndef POLYGLUE_PYTHON_OBJECT_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_OBJECT_FUNCTIONS_HPP

#include <Python.h>

#include <array>
#include <cstdint>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/unlocked.hpp>

namespace polyglue::python {

// Releases native objects and the whole attachment of Python.
class ObjectFunctions {
   public:
    static constexpr std::array<PyMethodDef, 2> all() noexcept { return {{{"release", ObjectFunctions::release, METH_O, nullptr}, {"close", ObjectFunctions::close, METH_O, nullptr}}}; }

   private:
    static PyObject* release(PyObject*, PyObject* object) noexcept {
        // clang-format off
        return Guard::run("PolyGlue.release", [&] {
            NativeObject::release(object);
            return Ref::borrow(Py_None);
        });
        // clang-format on
    }

    // The wait needs the interpreter lock free, because native code releases Python objects meanwhile.
    static PyObject* close(PyObject*, PyObject* timeoutMilliseconds) noexcept {
        // clang-format off
        return Guard::run("ServiceRegistry.close", [&] {
            const auto timeout = PyLong_AsUnsignedLongLong(timeoutMilliseconds);
            Raised::check(PyErr_Occurred() == nullptr);
            Unlocked::call(Attachment::close, static_cast<std::uint64_t>(timeout));
            return Ref::borrow(Py_None);
        });
        // clang-format on
    }
};

}  // namespace polyglue::python

#endif
