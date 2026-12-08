#ifndef POLYGLUE_PYTHON_STREAMS_HPP
#define POLYGLUE_PYTHON_STREAMS_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/notification.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <new>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>

namespace polyglue::python {

// The stream functions of the support runtime. A Python stream subscribes to its source, requests one item at a time, takes events through the generated glue of its item type and watches the subscription when no event is ready.
class Streams {
   public:
    // Consumes the source ticket whether or not the subscription succeeds.
    static PyObject* subscribe(PyObject*, PyObject* argument) noexcept {
        polyglue_token source{};

        if (!Words::readToken(argument, source)) {
            return nullptr;
        }

        polyglue_token subscription{};
        auto status = polyglue_stream_subscribe(source, &subscription);
        const auto released = polyglue_stream_release(source);

        if (status == POLYGLUE_OK && released != POLYGLUE_OK) {
            polyglue_stream_cancel(subscription);
            polyglue_stream_release(subscription);
            subscription = polyglue_token{};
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
        polyglue_token subscription{};

        if (!PyArg_ParseTuple(arguments, "OK", &words, &count) || !Words::readToken(words, subscription)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_request(subscription, count));
    }

    // Calls the signal once when the subscription has an event. The notification keeps the signal alive and may fire on any thread, before the watch returns too.
    static PyObject* watch(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        PyObject* signal = nullptr;
        polyglue_token subscription{};

        if (!PyArg_ParseTuple(arguments, "OO", &words, &signal) || !Words::readToken(words, subscription)) {
            return nullptr;
        }

        Py_INCREF(signal);
        polyglue_notification notification{signal, Streams::notify, Streams::forget};
        const auto status = polyglue_stream_watch(subscription, &notification);

        if (status != POLYGLUE_OK) {
            Py_DECREF(signal);
        }

        return PyLong_FromUnsignedLong(status);
    }

    static PyObject* cancel(PyObject*, PyObject* argument) noexcept {
        polyglue_token subscription{};

        if (!Words::readToken(argument, subscription)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_cancel(subscription));
    }

    static PyObject* release(PyObject*, PyObject* argument) noexcept {
        polyglue_token ticket{};

        if (!Words::readToken(argument, ticket)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_stream_release(ticket));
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
