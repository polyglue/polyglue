#ifndef POLYGLUE_PYTHON_REF_HPP
#define POLYGLUE_PYTHON_REF_HPP

#include <Python.h>

#include <utility>

namespace polyglue::python {

// Owns one strong Python reference and drops it when it goes out of scope. The interpreter lock must be held whenever a Ref changes.
class Ref {
   public:
    Ref() noexcept = default;

    static Ref steal(PyObject* object) noexcept {
        Ref ref;
        ref.storedObject = object;
        return ref;
    }

    static Ref borrow(PyObject* object) noexcept {
        Py_XINCREF(object);
        return steal(object);
    }

    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;

    Ref(Ref&& other) noexcept : storedObject(std::exchange(other.storedObject, nullptr)) {}

    Ref& operator=(Ref&& other) noexcept {
        if (this != &other) {
            Py_XDECREF(storedObject);
            storedObject = std::exchange(other.storedObject, nullptr);
        }

        return *this;
    }

    ~Ref() {
        Py_XDECREF(storedObject);
    }

    PyObject* get() const noexcept {
        return storedObject;
    }

    PyObject* release() noexcept {
        return std::exchange(storedObject, nullptr);
    }

    explicit operator bool() const noexcept {
        return storedObject != nullptr;
    }

   private:
    PyObject* storedObject = nullptr;
};

}  // namespace polyglue::python

#endif
