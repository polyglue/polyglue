#ifndef POLYGLUE_PYTHON_STREAMS_HPP
#define POLYGLUE_PYTHON_STREAMS_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/notification.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <new>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The stream functions of the support runtime. A Python stream subscribes to its source, requests one item at a time, takes events through the generated glue of its item type and watches the subscription when no event is ready.
class Streams {
   public:
    // Consumes the source ticket whether or not the subscription succeeds.
    static PyObject* subscribe(PyObject*, PyObject* argument) noexcept {
        abi::Token source{};

        if (!Words::readToken(argument, source)) {
            return nullptr;
        }

        abi::Token subscription{};
        auto status = polyglue_stream_subscribe(source, &subscription, nullptr);
        const auto released = polyglue_stream_release(source, nullptr);

        if (status == Status::Ok && released != Status::Ok) {
            polyglue_stream_cancel(subscription, nullptr);
            polyglue_stream_release(subscription, nullptr);
            subscription = abi::Token{};
            status = released;
        }

        auto words = Words::token(subscription);

        if (!words) {
            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }

    static PyObject* request(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        unsigned long long count = 0;
        abi::Token subscription{};

        if (!PyArg_ParseTuple(arguments, "OK", &words, &count) || !Words::readToken(words, subscription)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_request(subscription, count, nullptr));
    }

    // Calls the signal once when the subscription has an event. The notification keeps the signal alive and may fire on any thread, before the watch returns too.
    static PyObject* watch(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        PyObject* signal = nullptr;
        abi::Token subscription{};

        if (!PyArg_ParseTuple(arguments, "OO", &words, &signal) || !Words::readToken(words, subscription)) {
            return nullptr;
        }

        Py_INCREF(signal);
        abi::Notification notification{signal, Streams::notify, Streams::forget};
        const auto status = polyglue_stream_watch(subscription, &notification, nullptr);

        if (status != Status::Ok) {
            Py_DECREF(signal);
        }

        return PyLong_FromUnsignedLong(status);
    }

    static PyObject* cancel(PyObject*, PyObject* argument) noexcept {
        abi::Token subscription{};

        if (!Words::readToken(argument, subscription)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_cancel(subscription, nullptr));
    }

    static PyObject* release(PyObject*, PyObject* argument) noexcept {
        abi::Token ticket{};

        if (!Words::readToken(argument, ticket)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_release(ticket, nullptr));
    }

    // Creates a stream for a Python producer in the process runtime and returns its producer and source tickets.
    static PyObject* create(PyObject*, PyObject*) noexcept {
        abi::Token context{};
        auto status = polyglue_runtime_context(&context, nullptr);
        abi::Token producer{};
        abi::Token source{};

        if (status == Status::Ok) {
            status = polyglue_stream_create(context, abi::streamDefaultCapacity, &producer, &source, nullptr);
        }

        auto producerWords = Words::token(producer);
        auto sourceWords = Words::token(source);

        if (!producerWords || !sourceWords) {
            if (status == Status::Ok) {
                polyglue_stream_end(producer, Status::Cancelled, nullptr);
                polyglue_stream_release(producer, nullptr);
                polyglue_stream_release(source, nullptr);
            }

            return nullptr;
        }

        return Py_BuildValue("(INN)", static_cast<unsigned int>(status), producerWords.release(), sourceWords.release());
    }

    // Calls the signal once when the producer has demand or its subscriber goes away, like watch.
    static PyObject* producerWatch(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        PyObject* signal = nullptr;
        abi::Token producer{};

        if (!PyArg_ParseTuple(arguments, "OO", &words, &signal) || !Words::readToken(words, producer)) {
            return nullptr;
        }

        Py_INCREF(signal);
        abi::Notification notification{signal, Streams::notify, Streams::forget};
        const auto status = polyglue_stream_producer_watch(producer, &notification, nullptr);

        if (status != Status::Ok) {
            Py_DECREF(signal);
        }

        return PyLong_FromUnsignedLong(status);
    }

    static PyObject* end(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        unsigned int status = 0;
        abi::Token producer{};

        if (!PyArg_ParseTuple(arguments, "OI", &words, &status) || !Words::readToken(words, producer)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_end(producer, static_cast<Status>(status), nullptr));
    }

    // Ends a stream whose Python producer failed with the text of its exception as the message. Without memory for the message the stream still ends with the status.
    static PyObject* fail(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        unsigned int status = 0;
        PyObject* message = nullptr;
        abi::Token producer{};

        if (!PyArg_ParseTuple(arguments, "OIU", &words, &status, &message) || !Words::readToken(words, producer)) {
            return nullptr;
        }

        Py_ssize_t size = 0;
        const char* text = PyUnicode_AsUTF8AndSize(message, &size);

        if (text == nullptr) {
            return nullptr;
        }

        const abi::BytesView view{reinterpret_cast<const std::uint8_t*>(text), static_cast<std::uint64_t>(size)};
        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_publish(&details, static_cast<Status>(status), polyglue_error_text(""), polyglue_error_text("provider"), view);

        if (details == nullptr) {
            return PyLong_FromUnsignedLong(polyglue_stream_end(producer, static_cast<Status>(status), nullptr));
        }

        return PyLong_FromUnsignedLong(polyglue_stream_fail(producer, details, nullptr));
    }

   private:
    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        if (!Interpreter::running()) {
            return;
        }

        const Gil gil;
        const auto called = Ref::steal(PyObject_CallNoArgs(static_cast<PyObject*>(cookie)));

        if (!called) {
            PyErr_Clear();
        }
    }

    // Python code never runs after the interpreter started to stop, so the signal is then left to the interpreter.
    static void POLYGLUE_CALL forget(void* cookie) noexcept {
        if (!Interpreter::running()) {
            return;
        }

        const Gil gil;
        Py_DECREF(static_cast<PyObject*>(cookie));
    }
};

}  // namespace polyglue::python

#endif
