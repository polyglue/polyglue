#ifndef POLYGLUE_PYTHON_NUMBER_HPP
#define POLYGLUE_PYTHON_NUMBER_HPP

#include <Python.h>

#include <cmath>
#include <concepts>
#include <limits>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>

namespace polyglue::python {

// Integers and floating point numbers, which cross only when the C++ type holds the exact value.
class Number {
   public:
    template <std::integral T>
    static T integer(PyObject* value) {
        if (PyLong_Check(value) == 0 || PyBool_Check(value) != 0) {
            Raised::mismatch("int", value);
        }

        using Widest = std::conditional_t<std::signed_integral<T>, long long, unsigned long long>;
        const auto number = [&]() -> Widest {
            if constexpr (std::signed_integral<T>) {
                return PyLong_AsLongLong(value);
            } else {
                return PyLong_AsUnsignedLongLong(value);
            }
        }();

        if (PyErr_Occurred() != nullptr) {
            PyErr_Clear();
            throw RuntimeError(Status::InvalidArgument);
        }

        if (number < static_cast<Widest>(std::numeric_limits<T>::min()) || number > static_cast<Widest>(std::numeric_limits<T>::max())) {
            throw RuntimeError(Status::InvalidArgument);
        }

        return static_cast<T>(number);
    }

    template <std::integral T>
    static Ref integer(T value) {
        if constexpr (std::signed_integral<T>) {
            return Raised::require(PyLong_FromLongLong(value));
        } else {
            return Raised::require(PyLong_FromUnsignedLongLong(value));
        }
    }

    // An int is also a float, as in the type hints of Python.
    template <std::floating_point T>
    static T decimal(PyObject* value) {
        if ((PyFloat_Check(value) == 0 && PyLong_Check(value) == 0) || PyBool_Check(value) != 0) {
            Raised::mismatch("float", value);
        }

        const auto number = PyFloat_AsDouble(value);

        if (PyErr_Occurred() != nullptr) {
            PyErr_Clear();
            throw RuntimeError(Status::InvalidArgument);
        }

        if constexpr (sizeof(T) < sizeof(double)) {
            if (std::isfinite(number) && (std::abs(number) > std::numeric_limits<T>::max() || static_cast<double>(static_cast<T>(number)) != number)) {
                throw RuntimeError(Status::PrecisionLoss);
            }
        }

        return static_cast<T>(number);
    }
};

}  // namespace polyglue::python

#endif
