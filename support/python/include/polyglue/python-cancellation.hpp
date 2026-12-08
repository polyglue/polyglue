#ifndef POLYGLUE_PYTHON_CANCELLATION_HPP
#define POLYGLUE_PYTHON_CANCELLATION_HPP

#include <Python.h>

#include <polyglue/cancellation.h>
#include <polyglue/python-words.hpp>
#include <polyglue/service.h>

#include <cstdint>
#include <new>

namespace polyglue::python {

// The cancellation sources and tokens of the support runtime, as functions of the app binary. Each one returns its status first, so Python raises a typed error.
class Cancellation {
   public:
    static PyObject* sourceCreate(PyObject*, PyObject*) noexcept {
        polyglue_token context{};
        polyglue_token source{};
        auto status = polyglue_runtime_context(&context);

        if (status == POLYGLUE_OK) {
            status = polyglue_cancel_source_create(context, &source);
        }

        return Cancellation::tokenResult(status, source);
    }

    static PyObject* sourceToken(PyObject*, PyObject* argument) noexcept {
        polyglue_token source{};
        polyglue_token token{};

        if (!Words::readToken(argument, source)) {
            return nullptr;
        }

        return Cancellation::tokenResult(polyglue_cancel_source_token(source, &token), token);
    }

    static PyObject* sourceRequest(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_source_request);
    }

    static PyObject* sourceRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_source_release);
    }

    static PyObject* tokenRequested(PyObject*, PyObject* argument) noexcept {
        polyglue_token token{};
        std::uint8_t requested = 0;

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        const auto status = polyglue_cancel_token_requested(token, &requested);
        return Py_BuildValue("(IO)", static_cast<unsigned int>(status), requested != 0 ? Py_True : Py_False);
    }

    static PyObject* tokenRetain(PyObject*, PyObject* argument) noexcept {
        polyglue_token token{};
        polyglue_token retained{};

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        return Cancellation::tokenResult(polyglue_cancel_token_retain(token, &retained), retained);
    }

    static PyObject* tokenRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_token_release);
    }

    // Requests a call's source when a declared token is cancelled, so an async call ends for either reason. It returns the observer that ends the link.
    static PyObject* link(PyObject*, PyObject* arguments) noexcept {
        PyObject* declaredWords = nullptr;
        PyObject* sourceWords = nullptr;
        polyglue_token declared{};
        polyglue_token source{};

        if (!PyArg_ParseTuple(arguments, "OO", &declaredWords, &sourceWords) || !Words::readToken(declaredWords, declared) || !Words::readToken(sourceWords, source)) {
            return nullptr;
        }

        auto* target = new (std::nothrow) polyglue_token(source);

        if (target == nullptr) {
            return PyErr_NoMemory();
        }

        polyglue_notification notification{target, Cancellation::request, Cancellation::forget};
        polyglue_token observer{};
        const auto status = polyglue_cancel_token_subscribe(declared, &notification, &observer);

        if (status != POLYGLUE_OK) {
            delete target;
        }

        return Cancellation::tokenResult(status, observer);
    }

    static PyObject* observerRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_observer_release);
    }

    static inline PyMethodDef methods[] = {
        {"cancel_source_create", Cancellation::sourceCreate, METH_NOARGS, nullptr},
        {"cancel_source_token", Cancellation::sourceToken, METH_O, nullptr},
        {"cancel_source_request", Cancellation::sourceRequest, METH_O, nullptr},
        {"cancel_source_release", Cancellation::sourceRelease, METH_O, nullptr},
        {"cancel_token_requested", Cancellation::tokenRequested, METH_O, nullptr},
        {"cancel_token_retain", Cancellation::tokenRetain, METH_O, nullptr},
        {"cancel_token_release", Cancellation::tokenRelease, METH_O, nullptr},
        {"cancel_link", Cancellation::link, METH_VARARGS, nullptr},
        {"cancel_observer_release", Cancellation::observerRelease, METH_O, nullptr},
        {nullptr, nullptr, 0, nullptr},
    };

   private:
    // A source released after its call ended reports a stale handle, which needs no action.
    static void POLYGLUE_CALL request(void* cookie) noexcept {
        polyglue_cancel_source_request(*static_cast<polyglue_token*>(cookie));
    }

    static void POLYGLUE_CALL forget(void* cookie) noexcept {
        delete static_cast<polyglue_token*>(cookie);
    }

    static PyObject* apply(PyObject* argument, polyglue_status(POLYGLUE_CALL* action)(polyglue_token)) noexcept {
        polyglue_token token{};

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(action(token));
    }

    static PyObject* tokenResult(polyglue_status status, const polyglue_token& token) noexcept {
        auto words = Words::token(token);

        if (!words) {
            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }
};

}  // namespace polyglue::python

#endif
