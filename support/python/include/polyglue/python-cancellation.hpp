#ifndef POLYGLUE_PYTHON_CANCELLATION_HPP
#define POLYGLUE_PYTHON_CANCELLATION_HPP

#include <Python.h>

#include <polyglue/cancellation.h>
#include <polyglue/python-words.hpp>
#include <polyglue/service.h>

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

    static inline PyMethodDef methods[] = {
        {"cancel_source_create", Cancellation::sourceCreate, METH_NOARGS, nullptr},
        {"cancel_source_token", Cancellation::sourceToken, METH_O, nullptr},
        {"cancel_source_request", Cancellation::sourceRequest, METH_O, nullptr},
        {"cancel_source_release", Cancellation::sourceRelease, METH_O, nullptr},
        {"cancel_token_requested", Cancellation::tokenRequested, METH_O, nullptr},
        {"cancel_token_retain", Cancellation::tokenRetain, METH_O, nullptr},
        {"cancel_token_release", Cancellation::tokenRelease, METH_O, nullptr},
        {nullptr, nullptr, 0, nullptr},
    };

   private:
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
