#ifndef POLYGLUE_PYTHON_WEAK_HPP
#define POLYGLUE_PYTHON_WEAK_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The weak reference functions of the support runtime. A weak ticket names an implementation without keeping it alive, and upgrading it takes a strong owner only while the implementation lives.
class Weak {
   public:
    static PyObject* weaken(PyObject*, PyObject* argument) noexcept {
        abi::Token owner{};

        if (!Words::readToken(argument, owner)) {
            return nullptr;
        }

        abi::Token weak{};
        const auto status = static_cast<Status>(polyglue_provider_weaken(owner, &weak, nullptr));
        return Weak::ticketResult(status, weak);
    }

    // Answers the status and a new owner token while the implementation lives, or None after its last owner has gone.
    static PyObject* upgrade(PyObject*, PyObject* argument) noexcept {
        abi::Token weak{};

        if (!Words::readToken(argument, weak)) {
            return nullptr;
        }

        abi::Token owner{};
        std::uint32_t present = 0;
        const auto status = static_cast<Status>(polyglue_weak_upgrade(weak, &owner, &present, nullptr));

        if (status != Status::Ok || present == 0) {
            return Py_BuildValue("(IO)", static_cast<unsigned int>(status), Py_None);
        }

        auto words = Words::token(owner);

        if (!words) {
            polyglue_provider_release(owner, nullptr);
            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }

    static PyObject* retain(PyObject*, PyObject* argument) noexcept {
        abi::Token weak{};

        if (!Words::readToken(argument, weak)) {
            return nullptr;
        }

        abi::Token retained{};
        const auto status = static_cast<Status>(polyglue_weak_retain(weak, &retained, nullptr));
        return Weak::ticketResult(status, retained);
    }

    static PyObject* release(PyObject*, PyObject* argument) noexcept {
        abi::Token weak{};

        if (!Words::readToken(argument, weak)) {
            return nullptr;
        }

        return PyLong_FromUnsignedLong(polyglue_weak_release(weak, nullptr));
    }

   private:
    // A ticket that cannot reach Python is released here, so a failed conversion leaves nothing behind.
    static PyObject* ticketResult(Status status, const abi::Token& weak) noexcept {
        auto words = Words::token(weak);

        if (!words) {
            if (status == Status::Ok) {
                polyglue_weak_release(weak, nullptr);
            }

            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }
};

}  // namespace polyglue::python

#endif
