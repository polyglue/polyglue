#ifndef POLYGLUE_PYTHON_ERROR_HPP
#define POLYGLUE_PYTHON_ERROR_HPP

#include <Python.h>

#include <cstddef>
#include <polyglue/failure.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <string_view>

namespace polyglue::python {

// Failures between Python and native code. A PolyGlueError carries its status and message in both directions, and any other exception of Python becomes a provider failure with its text.
class Error {
   public:
    using Type = Import<"polyglue_support.error", "PolyGlueError">;
    using StatusType = Import<"polyglue_support.status", "PolyGlueStatus">;

    static void raise(const RuntimeError& error) noexcept {
        try {
            const auto& message = error.details().message();
            const auto status = Raised::require(PyObject_CallFunction(StatusType::get(), "I", static_cast<unsigned int>(error.status())));
            const char* name = polyglue_status_name(error.status());
            // The name of the status is already part of a PolyGlueError.
            const auto silent = message.empty() || (name != nullptr && message == name);
            const auto text = silent ? Ref::borrow(Py_None) : Raised::require(PyUnicode_DecodeUTF8(message.data(), static_cast<Py_ssize_t>(message.size()), "replace"));
            const auto exception = Raised::require(PyObject_CallFunctionObjArgs(Type::get(), status.get(), text.get(), nullptr));
            PyErr_SetObject(Type::get(), exception.get());
        } catch (const Raised&) {
            // Python already has the exception that says why it has no PolyGlueError.
            return;
        }
    }

    // Takes the raised exception as the failure of an operation.
    static RuntimeError take(std::string_view operation) noexcept {
        const auto exception = Ref::steal(PyErr_GetRaisedException());
        const auto failure = describe(exception.get(), operation);
        PyErr_Clear();
        return failure;
    }

    static RuntimeError describe(PyObject* exception, std::string_view operation) noexcept {
        try {
            if (Type::describes(exception)) {
                const auto status = Raised::require(PyObject_GetAttrString(exception, "status"));
                const auto message = Raised::require(PyObject_GetAttrString(exception, "message"));
                return detail::Failure::make(code(status.get()), operation, "provider", message.get() == Py_None ? std::string() : text(message.get()));
            }

            const auto described = text(exception);
            return detail::Failure::make(Status::ProviderFailed, operation, "provider", described.empty() ? std::string(Py_TYPE(exception)->tp_name) : described);
        } catch (...) {
            // The exception of an app may fail to describe itself.
            PyErr_Clear();
            return detail::Failure::make(Status::ProviderFailed, operation, "provider", Py_TYPE(exception)->tp_name);
        }
    }

    // Reads the exception a handler is handling as the failure of the value an implementation answered with.
    static RuntimeError refuse(std::string_view operation) noexcept {
        try {
            throw;
        } catch (const Raised&) {
            const auto failure = take(operation);
            return failure.status() == Status::ProviderFailed ? detail::Failure::make(Status::InvalidDescriptor, operation, "provider", failure.details().message()) : failure;
        } catch (...) {
            const auto failure = detail::Failure::current(operation, "provider");
            return failure.status() == Status::InvalidArgument ? detail::Failure::make(Status::InvalidDescriptor, operation, "provider", "The value is not valid for its type") : failure;
        }
    }

    // An operation cannot end with a status that says it is not over yet.
    static RuntimeError terminal(const RuntimeError& error) noexcept {
        const auto pending = error.status() == Status::DrainPending || error.status() == Status::NotReady;
        return pending ? detail::Failure::make(Status::ProviderFailed, error.details().operation(), "provider", error.what()) : error;
    }

   private:
    static Status code(PyObject* status) {
        const auto value = PyLong_AsLong(status);
        Raised::check(PyErr_Occurred() == nullptr);
        return static_cast<Status>(value);
    }

    static std::string text(PyObject* value) {
        const auto described = Raised::require(PyObject_Str(value));
        const auto encoded = Raised::require(PyUnicode_AsEncodedString(described.get(), "utf-8", "backslashreplace"));
        return {PyBytes_AS_STRING(encoded.get()), static_cast<std::size_t>(PyBytes_GET_SIZE(encoded.get()))};
    }
};

}  // namespace polyglue::python

#endif
