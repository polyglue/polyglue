#ifndef POLYGLUE_PYTHON_WORDS_HPP
#define POLYGLUE_PYTHON_WORDS_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-failure.hpp>
#include <polyglue/python-ref.hpp>
#include <span>
#include <vector>

namespace polyglue::python {

// Converts between Python lists and the words and byte slots the generated glue reads and writes. Every function runs with the interpreter lock held and sets a Python error when it fails.
class Words {
   public:
    static bool read(PyObject* list, std::span<std::uint64_t> output) noexcept {
        if (!PyList_Check(list) || PyList_GET_SIZE(list) != static_cast<Py_ssize_t>(output.size())) {
            PyErr_SetString(PyExc_TypeError, "PolyGlue words must be a list of the operation width");
            return false;
        }

        for (std::size_t index = 0; index < output.size(); ++index) {
            const auto word = PyLong_AsUnsignedLongLong(PyList_GET_ITEM(list, static_cast<Py_ssize_t>(index)));

            if (word == static_cast<unsigned long long>(-1) && PyErr_Occurred() != nullptr) {
                return false;
            }

            output[index] = static_cast<std::uint64_t>(word);
        }

        return true;
    }

    static Ref write(std::span<const std::uint64_t> words) noexcept {
        auto list = Ref::steal(PyList_New(static_cast<Py_ssize_t>(words.size())));

        if (!list) {
            return {};
        }

        for (std::size_t index = 0; index < words.size(); ++index) {
            auto word = Ref::steal(PyLong_FromUnsignedLongLong(words[index]));

            if (!word) {
                return {};
            }

            PyList_SET_ITEM(list.get(), static_cast<Py_ssize_t>(index), word.release());
        }

        return list;
    }

    static bool readToken(PyObject* tuple, abi::Token& token) noexcept {
        std::uint64_t words[4]{};

        if (!PyTuple_Check(tuple) || PyTuple_GET_SIZE(tuple) != 4) {
            PyErr_SetString(PyExc_TypeError, "A PolyGlue reference token is a tuple of four words");
            return false;
        }

        for (Py_ssize_t index = 0; index < 4; ++index) {
            const auto word = PyLong_AsUnsignedLongLong(PyTuple_GET_ITEM(tuple, index));

            if (word == static_cast<unsigned long long>(-1) && PyErr_Occurred() != nullptr) {
                return false;
            }

            words[index] = static_cast<std::uint64_t>(word);
        }

        token = {{words[0], words[1]}, words[2], words[3]};
        return true;
    }

    static Ref token(const abi::Token& token) noexcept {
        return Ref::steal(Py_BuildValue("(KKKK)", static_cast<unsigned long long>(token.origin[0]), static_cast<unsigned long long>(token.origin[1]), static_cast<unsigned long long>(token.context), static_cast<unsigned long long>(token.ticket)));
    }

    // Borrows the bytes of each present slot. The caller keeps the bytes objects alive while native code reads them.
    static bool readValues(PyObject* list, detail::ByteValues* values, std::uint32_t count, std::vector<Ref>& kept) noexcept {
        if (!PyList_Check(list) || PyList_GET_SIZE(list) != static_cast<Py_ssize_t>(values == nullptr ? 0 : count)) {
            PyErr_SetString(PyExc_TypeError, "PolyGlue byte slots must be a list of the operation width");
            return false;
        }

        for (std::uint32_t index = 0; values != nullptr && index < count; ++index) {
            auto* item = PyList_GET_ITEM(list, static_cast<Py_ssize_t>(index));

            if (item == Py_None) {
                continue;
            }

            char* data = nullptr;
            Py_ssize_t size = 0;

            if (!PyBytes_Check(item) || PyBytes_AsStringAndSize(item, &data, &size) != 0) {
                PyErr_SetString(PyExc_TypeError, "A PolyGlue byte slot is bytes or None");
                return false;
            }

            try {
                kept.push_back(Ref::borrow(item));
            } catch (const std::bad_alloc&) {
                PyErr_NoMemory();
                return false;
            }

            const abi::BytesView view{reinterpret_cast<const std::uint8_t*>(data), static_cast<std::uint64_t>(size)};

            if (values->borrow(index, view) != Status::Ok) {
                Failure::raise(Status::InvalidArgument, "The text and bytes of one call exceed the value limits");
                return false;
            }
        }

        return true;
    }

    // Copies each present slot into the owner native code gave, because the Python bytes die once the interpreter lock is released.
    static bool copyValues(PyObject* list, detail::ByteValues* values, std::uint32_t count) noexcept {
        if (!PyList_Check(list) || PyList_GET_SIZE(list) != static_cast<Py_ssize_t>(values == nullptr ? 0 : count)) {
            PyErr_SetString(PyExc_TypeError, "PolyGlue byte slots must be a list of the operation width");
            return false;
        }

        for (std::uint32_t index = 0; values != nullptr && index < count; ++index) {
            auto* item = PyList_GET_ITEM(list, static_cast<Py_ssize_t>(index));

            if (item == Py_None) {
                continue;
            }

            char* data = nullptr;
            Py_ssize_t size = 0;

            if (!PyBytes_Check(item) || PyBytes_AsStringAndSize(item, &data, &size) != 0) {
                PyErr_SetString(PyExc_TypeError, "A PolyGlue byte slot is bytes or None");
                return false;
            }

            abi::BytesView output{};

            if (values->allocate(index, static_cast<std::uint64_t>(size), output) != Status::Ok) {
                Failure::raise(Status::InvalidArgument, "The text and bytes of one call exceed the value limits");
                return false;
            }

            if (size != 0) {
                std::memcpy(const_cast<std::uint8_t*>(output.data), data, static_cast<std::size_t>(size));
            }
        }

        return true;
    }

    static Ref writeValues(const detail::ByteValues* values, std::uint32_t count) noexcept {
        const auto width = values == nullptr ? 0 : count;
        auto list = Ref::steal(PyList_New(static_cast<Py_ssize_t>(width)));

        if (!list) {
            return {};
        }

        for (std::uint32_t index = 0; index < width; ++index) {
            if (!values->has(index)) {
                PyList_SET_ITEM(list.get(), static_cast<Py_ssize_t>(index), Py_NewRef(Py_None));
                continue;
            }

            const auto view = values->view(index);
            auto bytes = Ref::steal(PyBytes_FromStringAndSize(reinterpret_cast<const char*>(view.data), static_cast<Py_ssize_t>(view.size)));

            if (!bytes) {
                return {};
            }

            PyList_SET_ITEM(list.get(), static_cast<Py_ssize_t>(index), bytes.release());
        }

        return list;
    }
};

}  // namespace polyglue::python

#endif
