#ifndef POLYGLUE_PYTHON_OBSERVERS_HPP
#define POLYGLUE_PYTHON_OBSERVERS_HPP

#include <Python.h>
#include <polyglue/service.h>

#include <polyglue/python-gil.hpp>
#include <polyglue/python-host.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-unlocked.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// Observes a service slot with a Python function. The runtime signals from any thread, so each signal takes the interpreter lock before it calls the function.
class Observers {
   public:
    static PyObject* observe(abi::ServiceKey key, PyObject* callback) noexcept {
        if (PyCallable_Check(callback) == 0) {
            PyErr_SetString(PyExc_TypeError, "observe expects a function that takes no arguments");
            return nullptr;
        }

        abi::Token scope{};
        abi::Token observation{};
        const auto opened = Host::scope(scope);

        if (opened != Status::Ok) {
            return Observers::tokenResult(opened, observation);
        }

        Py_INCREF(callback);
        abi::Notification notification{callback, Observers::signal, Observers::forget};
        const auto status = polyglue_service_observe(scope, key, &notification, &observation, nullptr);

        if (status != Status::Ok) {
            Py_DECREF(callback);
        }

        return Observers::tokenResult(status, observation);
    }

    static PyObject* close(PyObject*, PyObject* argument) noexcept {
        abi::Token observation{};

        if (!Words::readToken(argument, observation)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(Unlocked::call(polyglue_service_observation_close, observation, nullptr));
    }

   private:
    // A signal has no caller to raise into, so a failing function is reported the way Python reports any failing callback.
    static void POLYGLUE_CALL signal(void* cookie) noexcept {
        if (!Interpreter::running()) {
            return;
        }

        const Gil gil;
        auto* callback = static_cast<PyObject*>(cookie);
        PyObject* result = PyObject_CallNoArgs(callback);

        if (result == nullptr) {
            PyErr_WriteUnraisable(callback);
            return;
        }

        Py_DECREF(result);
    }

    static void POLYGLUE_CALL forget(void* cookie) noexcept {
        if (!Interpreter::running()) {
            return;
        }

        const Gil gil;
        Py_DECREF(static_cast<PyObject*>(cookie));
    }

    static PyObject* tokenResult(abi::Status status, const abi::Token& token) noexcept {
        auto words = Words::token(token);

        if (!words) {
            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }
};

}  // namespace polyglue::python

#endif
