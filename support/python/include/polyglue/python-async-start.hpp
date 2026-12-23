#ifndef POLYGLUE_PYTHON_ASYNC_START_HPP
#define POLYGLUE_PYTHON_ASYNC_START_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <vector>

namespace polyglue::python {

// The start of one async call from Python: the receiver, the argument words and byte slots and the Python consumer that receives its result.
class AsyncStart {
   public:
    bool parse(PyObject* arguments, bool receiver, std::uint32_t inputWidth, std::uint32_t inputSlots) noexcept {
        PyObject* owner = nullptr;
        PyObject* words = nullptr;
        PyObject* values = nullptr;

        if (!PyArg_ParseTuple(arguments, "OOOO", &owner, &words, &values, &storedConsumer)) {
            return false;
        }

        if (receiver && !Words::readToken(owner, storedOwner)) {
            return false;
        }

        try {
            storedInput.assign(inputWidth, 0);
        } catch (const std::bad_alloc&) {
            PyErr_NoMemory();
            return false;
        }

        if (inputSlots != 0) {
            storedInputValues = detail::ByteValues::create(inputSlots);

            if (!storedInputValues) {
                PyErr_NoMemory();
                return false;
            }
        }

        return Words::read(words, storedInput) && Words::readValues(values, storedInputValues.get(), inputSlots, storedKept);
    }

    const abi::Token* owner() const noexcept {
        return &storedOwner;
    }

    const std::uint64_t* arguments() const noexcept {
        return storedInput.data();
    }

    const detail::ByteValues* inputValues() const noexcept {
        return storedInputValues.get();
    }

    PyObject* consumer() const noexcept {
        return storedConsumer;
    }

   private:
    abi::Token storedOwner{};
    PyObject* storedConsumer = nullptr;
    std::vector<std::uint64_t> storedInput;
    std::unique_ptr<detail::ByteValues> storedInputValues;
    std::vector<Ref> storedKept;
};

}  // namespace polyglue::python

#endif
