#ifndef POLYGLUE_PYTHON_ARGUMENTS_HPP
#define POLYGLUE_PYTHON_ARGUMENTS_HPP

#include <Python.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <polyglue/python/raised.hpp>

namespace polyglue::python {

// The arguments of a call by position and by name, as a Python function takes them.
class Arguments {
   public:
    template <std::size_t Count>
    static std::array<PyObject*, Count> read(const char* operation, const std::array<const char*, Count>& names, PyObject* const* values, Py_ssize_t given, PyObject* keywords) {
        std::array<PyObject*, Count> result{};

        // The arguments of a callback have no names.
        if (given > static_cast<Py_ssize_t>(Count) || (given < static_cast<Py_ssize_t>(Count) && *names[static_cast<std::size_t>(given)] == '\0')) {
            PyErr_Format(PyExc_TypeError, "%s takes %zd arguments but %zd were given", operation, static_cast<Py_ssize_t>(Count), given);
            throw Raised();
        }

        std::copy_n(values, given, result.begin());

        for (Py_ssize_t index = 0; keywords != nullptr && index < PyTuple_GET_SIZE(keywords); ++index) {
            PyObject* keyword = PyTuple_GET_ITEM(keywords, index);
            const auto found = std::ranges::find_if(names, [&](const char* name) { return PyUnicode_CompareWithASCIIString(keyword, name) == 0; });
            const auto position = static_cast<std::size_t>(found - names.begin());

            if (found == names.end() || result[position] != nullptr) {
                PyErr_Format(PyExc_TypeError, found == names.end() ? "%s has no argument %R" : "%s got two values for the argument %R", operation, keyword);
                throw Raised();
            }

            result[position] = values[given + index];
        }

        const auto missing = std::ranges::find(result, nullptr);

        if (missing != result.end()) {
            PyErr_Format(PyExc_TypeError, "%s needs the argument %s", operation, names[static_cast<std::size_t>(missing - result.begin())]);
            throw Raised();
        }

        return result;
    }
};

}  // namespace polyglue::python

#endif
