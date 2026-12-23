#ifndef POLYGLUE_PYTHON_ASYNC_CALL_HPP
#define POLYGLUE_PYTHON_ASYNC_CALL_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/error-details.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-unlocked.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>
#include <span>
#include <vector>

namespace polyglue::python {

// One async call Python awaits. It holds the Python consumer of the call, and the thread that retires the operation delivers its result and its status to it under the interpreter lock.
class AsyncCall {
   public:
    using Deliver = abi::Status (*)(AsyncCall& call, abi::Token operation, abi::ErrorDetails** details) noexcept;

    AsyncCall(const AsyncCall&) = delete;
    AsyncCall& operator=(const AsyncCall&) = delete;

    // Holds a reference to the consumer. The caller holds the interpreter lock.
    static AsyncCall* create(PyObject* consumer, Deliver deliver) noexcept {
        auto* call = new (std::nothrow) AsyncCall(consumer, deliver);

        if (call == nullptr) {
            PyErr_NoMemory();
            return nullptr;
        }

        Py_INCREF(consumer);
        return call;
    }

    // Releases a call whose operation never started or was never watched. The caller holds the interpreter lock.
    static void discard(AsyncCall* call) noexcept {
        Py_DECREF(call->storedConsumer);
        delete call;
    }

    // Hands the call to the operation's notification, which owns it from here. A failed watch releases the operation and leaves the call to the caller.
    static abi::Status watch(AsyncCall* call, abi::Token operation) noexcept {
        call->storedOperation = operation;
        abi::Notification notification{call, AsyncCall::notify, AsyncCall::destroy};
        const auto status = polyglue_async_watch(operation, &notification, nullptr);

        if (status != Status::Ok) {
            polyglue_async_operation_release(operation, nullptr);
        }

        return status;
    }

    // Converts the result words and byte slots to Python and lets the consumer decode them. It runs inside the delivery, which holds the interpreter lock.
    Status materialize(std::span<const std::uint64_t> words, const detail::ByteValues* values, std::uint32_t slots) noexcept {
        auto pythonWords = Words::write(words);
        auto pythonValues = Words::writeValues(values, slots);

        if (!pythonWords || !pythonValues) {
            PyErr_Clear();
            return Status::ResourceExhausted;
        }

        auto returned = Ref::steal(PyObject_CallMethod(storedConsumer, "materialize", "(OO)", pythonWords.get(), pythonValues.get()));
        const auto code = returned ? PyLong_AsLong(returned.get()) : -1;

        if (code < 0 || code > static_cast<long>(Status::MissingBinary)) {
            PyErr_Clear();
            return Status::InvalidDescriptor;
        }

        return static_cast<Status>(code);
    }

   private:
    AsyncCall(PyObject* consumer, Deliver deliver) noexcept : storedConsumer(consumer), storedDeliver(deliver) {}

    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        static_cast<AsyncCall*>(cookie)->storedNotified.store(true, std::memory_order_release);
    }

    // Python code never runs after the interpreter started to stop, so the consumer is then left to the interpreter and only the operation is released.
    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* call = static_cast<AsyncCall*>(cookie);

        if (!Interpreter::running()) {
            if (call->storedNotified.load(std::memory_order_acquire)) {
                polyglue_async_operation_release(call->storedOperation, nullptr);
            }

            delete call;
            return;
        }

        const Gil gil;
        call->finish();
        AsyncCall::discard(call);
    }

    void finish() noexcept {
        if (!storedNotified.load(std::memory_order_acquire)) {
            return;
        }

        abi::ErrorDetails* details = nullptr;
        const auto status = storedDeliver(*this, storedOperation, &details);
        // The release drops the arguments and the result the operation holds, whose owners may be foreign code.
        const auto released = Unlocked::call(polyglue_async_operation_release, storedOperation, nullptr);
        const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);
        auto message = Ref::borrow(Py_None);

        if (owned) {
            const auto text = polyglue_error_details_message(owned.get());
            message = Ref::steal(PyUnicode_DecodeUTF8(reinterpret_cast<const char*>(text.data), static_cast<Py_ssize_t>(text.size), "replace"));
        }

        // Without memory for the message, Python still receives the status.
        if (!message) {
            PyErr_Clear();
            message = Ref::borrow(Py_None);
        }

        const auto completed = Ref::steal(PyObject_CallMethod(storedConsumer, "complete", "(IO)", static_cast<unsigned int>(released == Status::Ok ? status : released), message.get()));

        if (!completed) {
            PyErr_Clear();
        }
    }

    PyObject* storedConsumer;
    Deliver storedDeliver;
    abi::Token storedOperation{};
    std::atomic<bool> storedNotified{false};
};

}  // namespace polyglue::python

#endif
