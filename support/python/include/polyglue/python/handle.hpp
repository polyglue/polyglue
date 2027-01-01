#ifndef POLYGLUE_PYTHON_HANDLE_HPP
#define POLYGLUE_PYTHON_HANDLE_HPP

#include <Python.h>

#include <memory>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/unlocked.hpp>
#include <typeinfo>
#include <utility>

namespace polyglue::python {

// A Python object that owns one native value. Its value goes without the interpreter lock, because that may run code of another language.
template <typename T>
class Handle {
   public:
    static Ref create(std::unique_ptr<T> value) {
        auto handle = Raised::require(PyCapsule_New(value.get(), typeid(T).name(), Handle::destroy));
        (void)value.release();
        return handle;
    }

    static T& get(PyObject* handle) {
        auto* value = static_cast<T*>(PyCapsule_GetPointer(handle, typeid(T).name()));
        Raised::check(value != nullptr);
        return *value;
    }

   private:
    static void destroy(PyObject* handle) noexcept {
        std::unique_ptr<T> value(static_cast<T*>(PyCapsule_GetPointer(handle, typeid(T).name())));
        const Unlocked unlocked;
        value.reset();
    }
};

}  // namespace polyglue::python

#endif
