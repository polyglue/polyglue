#ifndef POLYGLUE_PYTHON_CANCELLATION_HPP
#define POLYGLUE_PYTHON_CANCELLATION_HPP

#include <Python.h>
#include <polyglue/cancellation.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The cancellation sources and tokens of the support runtime, as functions of the app binary. Each one returns its status first, so Python raises a typed error.
class Cancellation {
   public:
    static PyObject* sourceCreate(PyObject*, PyObject*) noexcept {
        abi::Token context{};
        abi::Token source{};
        auto status = polyglue_runtime_context(&context, nullptr);

        if (status == Status::Ok) {
            status = polyglue_cancel_source_create(context, &source, nullptr);
        }

        return Cancellation::tokenResult(status, source);
    }

    static PyObject* sourceToken(PyObject*, PyObject* argument) noexcept {
        abi::Token source{};
        abi::Token token{};

        if (!Words::readToken(argument, source)) {
            return nullptr;
        }

        return Cancellation::tokenResult(polyglue_cancel_source_token(source, &token, nullptr), token);
    }

    static PyObject* sourceRequest(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_source_request);
    }

    static PyObject* sourceRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_source_release);
    }

    static PyObject* tokenRequested(PyObject*, PyObject* argument) noexcept {
        abi::Token token{};
        std::uint8_t requested = 0;

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        const auto status = polyglue_cancel_token_requested(token, &requested, nullptr);
        return Py_BuildValue("(IO)", static_cast<unsigned int>(status), requested != 0 ? Py_True : Py_False);
    }

    static PyObject* tokenRetain(PyObject*, PyObject* argument) noexcept {
        abi::Token token{};
        abi::Token retained{};

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        return Cancellation::tokenResult(polyglue_cancel_token_retain(token, &retained, nullptr), retained);
    }

    static PyObject* tokenRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_token_release);
    }

    // Requests a call's source when a declared token is cancelled, so an async call ends for either reason. It returns the observer that ends the link.
    static PyObject* link(PyObject*, PyObject* arguments) noexcept {
        PyObject* declaredWords = nullptr;
        PyObject* sourceWords = nullptr;
        abi::Token declared{};
        abi::Token source{};

        if (!PyArg_ParseTuple(arguments, "OO", &declaredWords, &sourceWords) || !Words::readToken(declaredWords, declared) || !Words::readToken(sourceWords, source)) {
            return nullptr;
        }

        auto* target = new (std::nothrow) abi::Token(source);

        if (target == nullptr) {
            return PyErr_NoMemory();
        }

        abi::Notification notification{target, Cancellation::request, Cancellation::forget};
        abi::Token observer{};
        const auto status = polyglue_cancel_token_subscribe(declared, &notification, &observer, nullptr);

        if (status != Status::Ok) {
            delete target;
        }

        return Cancellation::tokenResult(status, observer);
    }

    static PyObject* observerRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_observer_release);
    }

   private:
    // A source released after its call ended reports a stale handle, which needs no action.
    static void POLYGLUE_CALL request(void* cookie) noexcept {
        polyglue_cancel_source_request(*static_cast<abi::Token*>(cookie), nullptr);
    }

    static void POLYGLUE_CALL forget(void* cookie) noexcept {
        delete static_cast<abi::Token*>(cookie);
    }

    static PyObject* apply(PyObject* argument, abi::Status(POLYGLUE_CALL* action)(abi::Token, abi::ErrorDetails**)) noexcept {
        abi::Token token{};

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(action(token, nullptr));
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
