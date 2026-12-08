#ifndef POLYGLUE_PYTHON_PROVIDER_HPP
#define POLYGLUE_PYTHON_PROVIDER_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-job.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status-code.hpp>
#include <span>
#include <string_view>

namespace polyglue::python {

// A Python implementation bound to native code. It owns the dispatcher the generated Python code builds, and native code may call it from any thread.
class Provider {
   public:
    explicit Provider(PyObject* dispatcher) noexcept : storedDispatcher(dispatcher) {}

    Provider(const Provider&) = delete;
    Provider& operator=(const Provider&) = delete;

    // The dispatcher is released with the interpreter lock, and never after the interpreter started to finalize.
    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);

        if (Interpreter::running()) {
            const Gil gil;
            Py_XDECREF(provider->storedDispatcher);
        }

        delete provider;
    }

    Status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** details, std::string_view operationName) const noexcept {
        const abi::BytesView name{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};

        if (!Interpreter::running()) {
            polyglue_error_details_publish(details, Status::InvalidState, name, polyglue_error_text("entry"), polyglue_error_text("The Python interpreter is not running"));
            return Status::InvalidState;
        }

        const Gil gil;
        auto words = Words::write(input);
        auto values = Words::writeValues(inputValues, static_cast<std::uint32_t>(input.size()));

        if (!words || !values) {
            PyErr_Clear();
            return Status::ResourceExhausted;
        }

        auto returned = Ref::steal(PyObject_CallFunction(storedDispatcher, "(IOO)", static_cast<unsigned int>(operation), words.get(), values.get()));

        if (!returned) {
            return Provider::failure(details, name);
        }

        PyObject* outputWords = nullptr;
        PyObject* outputBytes = nullptr;

        if (!PyArg_ParseTuple(returned.get(), "OO", &outputWords, &outputBytes) || !Words::read(outputWords, output) || !Words::copyValues(outputBytes, outputValues, static_cast<std::uint32_t>(output.size()))) {
            PyErr_Clear();
            polyglue_error_details_publish(details, Status::ProviderFailed, name, polyglue_error_text("result"), polyglue_error_text("The Python implementation returned a value of the wrong type"));
            return Status::ProviderFailed;
        }

        return Status::Ok;
    }

    // Hands an async operation to the Python dispatcher with its argument words and its job, and the dispatcher schedules the implementation on its event loop. Once the job is in its capsule the operation is Python's, so a dispatcher failure fails the operation and the entry still succeeds.
    Status start(std::uint32_t operation, std::span<const std::uint64_t> input, const detail::ByteValues* inputValues, Job* job) const noexcept {
        if (job == nullptr) {
            return Status::ResourceExhausted;
        }

        if (!Interpreter::running()) {
            delete job;
            return Status::InvalidState;
        }

        const Gil gil;
        auto words = Words::write(input);
        auto values = Words::writeValues(inputValues, static_cast<std::uint32_t>(input.size()));

        if (!words || !values) {
            PyErr_Clear();
            delete job;
            return Status::ResourceExhausted;
        }

        const auto name = job->operationName();
        auto capsule = Job::capsule(job);

        if (!capsule) {
            return Status::ResourceExhausted;
        }

        auto returned = Ref::steal(PyObject_CallFunction(storedDispatcher, "(IOOO)", static_cast<unsigned int>(operation), words.get(), values.get(), capsule.get()));

        if (!returned) {
            abi::ErrorDetails* details = nullptr;
            const auto status = Provider::failure(&details, name);
            Job::fail(capsule.get(), status, details);
        }

        return Status::Ok;
    }

    template <typename Table, typename Bind>
    static Status bind(PyObject* dispatcher, const Table& table, Bind bindNative, abi::Token* owner) noexcept {
        abi::Token context{};
        const auto opened = polyglue_runtime_context(&context);

        if (opened != Status::Ok) {
            return opened;
        }

        auto* provider = new (std::nothrow) Provider(dispatcher);

        if (provider == nullptr) {
            return Status::ResourceExhausted;
        }

        Py_INCREF(dispatcher);
        const auto status = bindNative(context, &table, provider, Provider::destroy, owner);

        if (status != Status::Ok) {
            Py_DECREF(dispatcher);
            delete provider;
        }

        return status;
    }

   private:
    // A PolyGlueError keeps its status. Any other exception becomes a provider failure, because Python exceptions never cross the C ABI. The exception text becomes the message of the details.
    static Status failure(abi::ErrorDetails** details, abi::BytesView name) noexcept {
        auto* raised = PyErr_GetRaisedException();
        auto exception = Ref::steal(raised);
        auto status = Status::ProviderFailed;

        if (exception && PyObject_HasAttrString(exception.get(), "status") != 0) {
            auto value = Ref::steal(PyObject_GetAttrString(exception.get(), "status"));
            const auto code = value ? PyLong_AsLong(value.get()) : -1;

            if (code > 0 && code <= static_cast<long>(StatusCode::code(Status::MissingBinary))) {
                status = static_cast<Status>(code);
            }
        }

        if (exception) {
            auto text = Ref::steal(PyObject_Str(exception.get()));
            Py_ssize_t size = 0;
            const char* message = text ? PyUnicode_AsUTF8AndSize(text.get(), &size) : nullptr;

            if (message != nullptr) {
                polyglue_error_details_publish(details, status, name, polyglue_error_text("provider"), abi::BytesView{reinterpret_cast<const std::uint8_t*>(message), static_cast<std::uint64_t>(size)});
            }
        }

        PyErr_Clear();
        return status;
    }

    PyObject* storedDispatcher;
};

}  // namespace polyglue::python

#endif
