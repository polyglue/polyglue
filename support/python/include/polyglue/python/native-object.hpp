#ifndef POLYGLUE_PYTHON_NATIVE_OBJECT_HPP
#define POLYGLUE_PYTHON_NATIVE_OBJECT_HPP

#include <Python.h>

#include <memory>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::python {

// The Python objects that own a native value, which are instances of NativeObject.
class NativeObject {
   public:
    using Type = Import<"polyglue_support.native_object", "NativeObject">;

    // Makes an object without running code of its class.
    template <typename T>
    static Ref create(PyObject* type, T value) {
        const auto handle = Handle<T>::create(std::make_unique<T>(std::move(value)));
        auto* native = reinterpret_cast<PyTypeObject*>(type);
        auto object = Raised::require(native->tp_alloc(native, 0));
        Raised::check(PyObject_SetAttrString(object.get(), slot, handle.get()) == 0);
        return object;
    }

    // The native value of an object that was not released.
    template <typename T>
    static T& value(PyObject* object) {
        return Handle<T>::get(handle(object).get());
    }

    static void release(PyObject* object) {
        if (PyObject_HasAttrString(object, slot) != 0) {
            Raised::check(PyObject_DelAttrString(object, slot) == 0);
        }
    }

   private:
    static constexpr const char* slot = "polyglue_handle";

    static Ref handle(PyObject* object) {
        auto handle = Ref::steal(PyObject_GetAttrString(object, slot));

        if (!handle) {
            PyErr_Clear();
            throw RuntimeError(Status::StaleHandle);
        }

        return handle;
    }
};

}  // namespace polyglue::python

#endif
