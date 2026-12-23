#ifndef POLYGLUE_PYTHON_CANCELLATION_HPP
#define POLYGLUE_PYTHON_CANCELLATION_HPP

#include <Python.h>
#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/service.h>

#include <cstdint>
#include <polyglue/python-unlocked.hpp>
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

    // Cancels an async operation Python awaits. An operation that already ended needs no action.
    static PyObject* operation(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_async_cancel);
    }

    static PyObject* tokenRelease(PyObject*, PyObject* argument) noexcept {
        return Cancellation::apply(argument, polyglue_cancel_token_release);
    }

   private:
    static PyObject* apply(PyObject* argument, abi::Status(POLYGLUE_CALL* action)(abi::Token, abi::ErrorDetails**)) noexcept {
        abi::Token token{};

        if (!Words::readToken(argument, token)) {
            return nullptr;
        }

        // A cancellation runs its observers, which may be foreign code.
        return PyLong_FromUnsignedLong(Unlocked::call(action, token, nullptr));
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
