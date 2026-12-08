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

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, polyglue_error_details** details, std::string_view operationName) const noexcept {
        const polyglue_bytes_view name{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};

        if (!Interpreter::running()) {
            polyglue_error_details_publish(details, POLYGLUE_INVALID_STATE, name, polyglue_error_text("entry"), polyglue_error_text("The Python interpreter is not running"));
            return POLYGLUE_INVALID_STATE;
        }

        const Gil gil;
        auto words = Words::write(input);
        auto values = Words::writeValues(inputValues, static_cast<std::uint32_t>(input.size()));

        if (!words || !values) {
            PyErr_Clear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        auto returned = Ref::steal(PyObject_CallFunction(storedDispatcher, "(IOO)", static_cast<unsigned int>(operation), words.get(), values.get()));

        if (!returned) {
            return Provider::failure(details, name);
        }

        PyObject* outputWords = nullptr;
        PyObject* outputBytes = nullptr;

        if (!PyArg_ParseTuple(returned.get(), "OO", &outputWords, &outputBytes) || !Words::read(outputWords, output) || !Words::copyValues(outputBytes, outputValues, static_cast<std::uint32_t>(output.size()))) {
            PyErr_Clear();
            polyglue_error_details_publish(details, POLYGLUE_PROVIDER_FAILED, name, polyglue_error_text("result"), polyglue_error_text("The Python implementation returned a value of the wrong type"));
            return POLYGLUE_PROVIDER_FAILED;
        }

        return POLYGLUE_OK;
    }

    // Hands an async operation to the Python dispatcher with its argument words and its job, and the dispatcher schedules the implementation on its event loop. Once the job is in its capsule the operation is Python's, so a dispatcher failure fails the operation and the entry still succeeds.
    polyglue_status start(std::uint32_t operation, std::span<const std::uint64_t> input, const detail::ByteValues* inputValues, Job* job) const noexcept {
        if (job == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        if (!Interpreter::running()) {
            delete job;
            return POLYGLUE_INVALID_STATE;
        }

        const Gil gil;
        auto words = Words::write(input);
        auto values = Words::writeValues(inputValues, static_cast<std::uint32_t>(input.size()));

        if (!words || !values) {
            PyErr_Clear();
            delete job;
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto name = job->operationName();
        auto capsule = Job::capsule(job);

        if (!capsule) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        auto returned = Ref::steal(PyObject_CallFunction(storedDispatcher, "(IOOO)", static_cast<unsigned int>(operation), words.get(), values.get(), capsule.get()));

        if (!returned) {
            polyglue_error_details* details = nullptr;
            const auto status = Provider::failure(&details, name);
            Job::fail(capsule.get(), status, details);
        }

        return POLYGLUE_OK;
    }

    template <typename Table, typename Bind>
    static polyglue_status bind(PyObject* dispatcher, const Table& table, Bind bindNative, polyglue_token* owner) noexcept {
        polyglue_token context{};
        const auto opened = polyglue_runtime_context(&context);

        if (opened != POLYGLUE_OK) {
            return opened;
        }

        auto* provider = new (std::nothrow) Provider(dispatcher);

        if (provider == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        Py_INCREF(dispatcher);
        const auto status = bindNative(context, &table, provider, Provider::destroy, owner);

        if (status != POLYGLUE_OK) {
            Py_DECREF(dispatcher);
            delete provider;
        }

        return status;
    }

   private:
    // A PolyGlueError keeps its status. Any other exception becomes a provider failure, because Python exceptions never cross the C ABI. The exception text becomes the message of the details.
    static polyglue_status failure(polyglue_error_details** details, polyglue_bytes_view name) noexcept {
        auto* raised = PyErr_GetRaisedException();
        auto exception = Ref::steal(raised);
        auto status = POLYGLUE_PROVIDER_FAILED;

        if (exception && PyObject_HasAttrString(exception.get(), "status") != 0) {
            auto value = Ref::steal(PyObject_GetAttrString(exception.get(), "status"));
            const auto code = value ? PyLong_AsLong(value.get()) : -1;

            if (code > 0 && code <= POLYGLUE_STATUS_LAST) {
                status = static_cast<polyglue_status>(code);
            }
        }

        if (exception) {
            auto text = Ref::steal(PyObject_Str(exception.get()));
            Py_ssize_t size = 0;
            const char* message = text ? PyUnicode_AsUTF8AndSize(text.get(), &size) : nullptr;

            if (message != nullptr) {
                polyglue_error_details_publish(details, status, name, polyglue_error_text("provider"), polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(message), static_cast<std::uint64_t>(size)});
            }
        }

        PyErr_Clear();
        return status;
    }

    PyObject* storedDispatcher;
};

}  // namespace polyglue::python

#endif
