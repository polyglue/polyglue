#ifndef POLYGLUE_PYTHON_HOST_HPP
#define POLYGLUE_PYTHON_HOST_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/python-unlocked.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The one attachment of the Python interpreter in the process runtime. Python binds its implementations, functions and observations in it.
class Host {
   public:
    static Status scope(abi::Token& output) noexcept {
        return attachment().scope(nullptr, output);
    }

    // Marks a ticket as held by Python, so a call through it fails once Python closes.
    static Status hold(const abi::Token& ticket) noexcept {
        abi::Token attached{};
        const auto status = Host::scope(attached);
        return status == Status::Ok ? static_cast<Status>(polyglue_attachment_hold(attached, ticket, nullptr)) : status;
    }

    static PyObject* holdTicket(PyObject*, PyObject* argument) noexcept {
        abi::Token ticket{};

        if (!Words::readToken(argument, ticket)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(static_cast<unsigned long>(Host::hold(ticket)));
    }

    // The wait gives up the interpreter lock, because native code needs it to release the Python objects it holds.
    static PyObject* close(PyObject*, PyObject* argument) noexcept {
        const auto timeoutMilliseconds = PyLong_AsUnsignedLongLong(argument);

        if (PyErr_Occurred() != nullptr) {
            return nullptr;
        }

        Status status{};

        {
            const Unlocked unlocked;
            status = attachment().close(static_cast<std::uint64_t>(timeoutMilliseconds));
        }

        return PyLong_FromUnsignedLong(static_cast<unsigned long>(status));
    }

   private:
    // Python knows the threads that have a thread state of its interpreter.
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept {
        return PyGILState_GetThisThreadState() != nullptr ? 1 : 0;
    }

    static detail::HostAttachment& attachment() noexcept {
        static detail::HostAttachment stored(isCurrent);
        return stored;
    }
};

}  // namespace polyglue::python

#endif
