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

// The start of one async call from Python: the receiver, the argument words and byte slots, the cancellation token the call observes and the Python consumer that receives its result.
class AsyncStart {
   public:
    bool parse(PyObject* arguments, bool receiver, std::uint32_t inputWidth, std::uint32_t inputSlots) noexcept {
        PyObject* owner = nullptr;
        PyObject* words = nullptr;
        PyObject* values = nullptr;
        PyObject* cancellation = nullptr;

        if (!PyArg_ParseTuple(arguments, "OOOOO", &owner, &words, &values, &cancellation, &storedConsumer)) {
            return false;
        }

        if ((receiver && !Words::readToken(owner, storedOwner)) || !Words::readToken(cancellation, storedCancellation)) {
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

    const polyglue_token* owner() const noexcept {
        return &storedOwner;
    }

    const std::uint64_t* arguments() const noexcept {
        return storedInput.data();
    }

    const detail::ByteValues* inputValues() const noexcept {
        return storedInputValues.get();
    }

    polyglue_token cancellation() const noexcept {
        return storedCancellation;
    }

    PyObject* consumer() const noexcept {
        return storedConsumer;
    }

   private:
    polyglue_token storedOwner{};
    polyglue_token storedCancellation{};
    PyObject* storedConsumer = nullptr;
    std::vector<std::uint64_t> storedInput;
    std::unique_ptr<detail::ByteValues> storedInputValues;
    std::vector<Ref> storedKept;
};

}  // namespace polyglue::python

#endif
