#ifndef POLYGLUE_PYTHON_CALL_HPP
#define POLYGLUE_PYTHON_CALL_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <utility>
#include <vector>

namespace polyglue::python {

// One call from Python into native code. It holds the decoded words and byte slots, so native code runs without the interpreter lock.
class Call {
   public:
    bool parse(PyObject* arguments, bool receiver, std::uint32_t inputWidth, std::uint32_t inputSlots, std::uint32_t outputWidth, std::uint32_t outputSlots) noexcept {
        PyObject* owner = nullptr;
        PyObject* words = nullptr;
        PyObject* values = nullptr;

        if (!PyArg_ParseTuple(arguments, "OOO", &owner, &words, &values)) {
            return false;
        }

        if (receiver && !Words::readToken(owner, storedOwner)) {
            return false;
        }

        try {
            storedInput.assign(inputWidth, 0);
            storedOutput.assign(outputWidth, 0);
        } catch (const std::bad_alloc&) {
            PyErr_NoMemory();
            return false;
        }

        if (inputSlots != 0) {
            storedInputValues = detail::ByteValues::create(inputSlots);
        }

        if (outputSlots != 0) {
            storedOutputValues = detail::ByteValues::create(outputSlots);
        }

        if ((inputSlots != 0 && !storedInputValues) || (outputSlots != 0 && !storedOutputValues)) {
            PyErr_NoMemory();
            return false;
        }

        storedOutputSlots = outputSlots;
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

    std::uint64_t* result() noexcept {
        return storedOutput.data();
    }

    detail::ByteValues* outputValues() noexcept {
        return storedOutputValues.get();
    }

    polyglue_error_details** details() noexcept {
        return &storedDetails;
    }

    // Returns the status, the result words, the result byte slots and the message of the details, so the generated Python code raises the typed error.
    PyObject* finish(polyglue_status status) noexcept {
        const std::unique_ptr<polyglue_error_details, decltype(&polyglue_error_details_destroy)> details(std::exchange(storedDetails, nullptr), polyglue_error_details_destroy);
        auto words = Words::write(storedOutput);
        auto values = Words::writeValues(storedOutputValues.get(), storedOutputSlots);
        auto message = Ref::borrow(Py_None);

        if (details) {
            const auto text = polyglue_error_details_message(details.get());
            message = Ref::steal(PyUnicode_DecodeUTF8(reinterpret_cast<const char*>(text.data), static_cast<Py_ssize_t>(text.size), "replace"));
        }

        if (!words || !values || !message) {
            return nullptr;
        }

        return Py_BuildValue("(INNN)", static_cast<unsigned int>(status), words.release(), values.release(), message.release());
    }

    Call() noexcept = default;
    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

    ~Call() {
        polyglue_error_details_destroy(storedDetails);
    }

   private:
    polyglue_token storedOwner{};
    std::vector<std::uint64_t> storedInput;
    std::vector<std::uint64_t> storedOutput;
    std::unique_ptr<detail::ByteValues> storedInputValues;
    std::unique_ptr<detail::ByteValues> storedOutputValues;
    std::vector<Ref> storedKept;
    std::uint32_t storedOutputSlots = 0;
    polyglue_error_details* storedDetails = nullptr;
};

}  // namespace polyglue::python

#endif
