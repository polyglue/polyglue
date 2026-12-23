#ifndef POLYGLUE_PYTHON_FAILURE_HPP
#define POLYGLUE_PYTHON_FAILURE_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/python-ref.hpp>
#include <polyglue/status.hpp>
#include <string_view>
#include <utility>

namespace polyglue::python {

// The raised Python exception as native code reports it. The support runtime decides its status and its text, so every path from Python to native code agrees. The interpreter lock must be held while it lives.
class Failure {
   public:
    // Takes the raised exception, which is no longer raised afterwards.
    static Failure take() noexcept {
        Failure failure(Ref::steal(PyErr_GetRaisedException()));
        const auto module = failure.storedException ? Ref::steal(PyImport_ImportModule("polyglue_support.error")) : Ref();
        const auto type = module ? Ref::steal(PyObject_GetAttrString(module.get(), "PolyGlueError")) : Ref();
        failure.storedDescription = type ? Ref::steal(PyObject_CallMethod(type.get(), "describe", "O", failure.storedException.get())) : Ref();
        PyObject* code = nullptr;
        PyObject* text = nullptr;

        if (failure.storedDescription && PyArg_ParseTuple(failure.storedDescription.get(), "OO", &code, &text) != 0) {
            const auto status = PyLong_AsLong(code);
            failure.storedStatus = status > 0 && status <= static_cast<long>(Status::MissingBinary) ? static_cast<Status>(status) : Status::ProviderFailed;
            Py_ssize_t size = 0;
            const char* data = text != Py_None ? PyUnicode_AsUTF8AndSize(text, &size) : nullptr;
            failure.storedText = data != nullptr ? std::string_view(data, static_cast<std::size_t>(size)) : std::string_view();
        }

        PyErr_Clear();
        return failure;
    }

    // The status an async operation or a stream may end with. DRAIN_PENDING and NOT_READY describe a call that is not over, so they become a provider failure.
    static Status terminal(Status status) noexcept {
        return status > Status::Ok && status <= Status::MissingBinary && status != Status::DrainPending && status != Status::NotReady ? status : Status::ProviderFailed;
    }

    // Raises a PolyGlueError with a status and a message.
    static void raise(Status status, const char* message) noexcept {
        const auto module = Ref::steal(PyImport_ImportModule("polyglue_support.error"));
        const auto type = module ? Ref::steal(PyObject_GetAttrString(module.get(), "PolyGlueError")) : Ref();
        const auto statuses = type ? Ref::steal(PyImport_ImportModule("polyglue_support.status")) : Ref();
        const auto code = statuses ? Ref::steal(PyObject_CallMethod(statuses.get(), "PolyGlueStatus", "I", static_cast<unsigned int>(status))) : Ref();
        const auto error = code ? Ref::steal(PyObject_CallFunction(type.get(), "Os", code.get(), message)) : Ref();

        if (error) {
            PyErr_SetObject(type.get(), error.get());
        }
    }

    Status status() const noexcept {
        return storedStatus;
    }

    // The text is empty when the exception has none or cannot describe itself. It lives as long as this failure.
    std::string_view text() const noexcept {
        return storedText;
    }

    abi::BytesView message() const noexcept {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(storedText.data()), storedText.size()};
    }

    const char* type() const noexcept {
        return storedException ? Py_TYPE(storedException.get())->tp_name : "an exception without a description";
    }

   private:
    explicit Failure(Ref exception) noexcept : storedException(std::move(exception)) {}

    Ref storedException;
    Ref storedDescription;
    std::string_view storedText;
    Status storedStatus = Status::ProviderFailed;
};

}  // namespace polyglue::python

#endif
