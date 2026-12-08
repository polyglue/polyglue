#ifndef POLYGLUE_PYTHON_CREATORS_HPP
#define POLYGLUE_PYTHON_CREATORS_HPP

#include <Python.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
#include <string>
#include <string_view>

namespace polyglue::python {

// Creates a Python implementation the IDL names when native code first finds its service slot empty. The glue is part of the app binary, so the creation imports the class itself, under the interpreter lock, on the calling thread.
class Creators {
   public:
    static void declare(polyglue_service_key key, std::string_view implementation, polyglue_service_function create) noexcept {
        polyglue_service_declare_function(key, POLYGLUE_SERVICE_LANGUAGE_PYTHON, {reinterpret_cast<const std::uint8_t*>(implementation.data()), implementation.size()}, create);
    }

    // The implementation is a module path and a class, and the interface class lives in the generated bindings module of its package.
    static polyglue_status create(const char* service, const char* implementation, const char* bindings, const char* interface, bool asynchronous, polyglue_error_details** details) noexcept {
        try {
            const std::string name(implementation);

            if (!Interpreter::running()) {
                return fail(POLYGLUE_NOT_READY, service, "Python is not running in this process, so it cannot create " + name + " for " + std::string(service) + ". Start Python and import the app before native code uses this service, or set the service in its slot", details);
            }

            const Gil gil;

            // The coroutines of an implementation run on the event loop of the thread that creates it. A thread without one leaves the slot empty, so a later call from the loop creates it.
            if (asynchronous && !Creators::looping()) {
                return fail(POLYGLUE_NOT_READY, service, name + " implements async operations of " + std::string(service) + ", so the first call that creates it must come from a thread that runs an asyncio event loop, which then runs its coroutines. Call the service from the event loop first, or set it in its slot inside the loop", details);
            }

            const auto separator = name.rfind('.');
            const auto module = Ref::steal(PyImport_ImportModule(name.substr(0, separator).c_str()));
            const auto type = module ? Ref::steal(PyObject_GetAttrString(module.get(), name.substr(separator + 1).c_str())) : Ref();
            const auto instance = type ? Ref::steal(PyObject_CallNoArgs(type.get())) : Ref();

            if (!instance) {
                return fail(POLYGLUE_PROVIDER_FAILED, service, "Creating " + name + " for " + std::string(service) + " failed: " + raised(), details);
            }

            const auto contract = Ref::steal(PyImport_ImportModule(bindings));
            const auto expected = contract ? Ref::steal(PyObject_GetAttrString(contract.get(), interface)) : Ref();

            if (!expected) {
                return fail(POLYGLUE_INCOMPATIBLE_CONTRACT, service, "The generated Python package of " + std::string(service) + " cannot be imported: " + raised(), details);
            }

            const auto matches = PyObject_IsInstance(instance.get(), expected.get());

            if (matches != 1) {
                PyErr_Clear();
                return fail(POLYGLUE_INCOMPATIBLE_CONTRACT, service, name + " does not implement " + std::string(interface) + ", so it cannot be the implementation of " + std::string(service), details);
            }

            const auto slot = Ref::steal(PyObject_GetAttrString(expected.get(), "polyglue_service"));
            const auto set = slot ? Ref::steal(PyObject_CallMethod(slot.get(), "set", "O", instance.get())) : Ref();

            if (!set) {
                const auto status = raisedStatus();
                return fail(status, service, "Setting " + name + " for " + std::string(service) + " failed: " + raised(), details);
            }

            return POLYGLUE_OK;
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

   private:
    static polyglue_status fail(polyglue_status status, const char* service, const std::string& message, polyglue_error_details** details) noexcept {
        const std::string_view operation(service);
        const polyglue_bytes_view phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
        polyglue_error_details_create(status, {reinterpret_cast<const std::uint8_t*>(operation.data()), operation.size()}, phase, {reinterpret_cast<const std::uint8_t*>(message.data()), message.size()}, details);
        return status;
    }

    // A PolyGlueError keeps its status, and any other exception is a provider failure. The exception stays raised for the message.
    static polyglue_status raisedStatus() noexcept {
        const auto error = Ref::steal(PyErr_GetRaisedException());
        const auto status = error ? Ref::steal(PyObject_GetAttrString(error.get(), "status")) : Ref();
        const auto code = status && PyLong_Check(status.get()) ? PyLong_AsUnsignedLong(status.get()) : 0UL;
        PyErr_Clear();
        PyErr_SetRaisedException(Ref::borrow(error.get()).release());
        return code > 0 && code <= POLYGLUE_STATUS_LAST ? static_cast<polyglue_status>(code) : POLYGLUE_PROVIDER_FAILED;
    }

    // Whether this thread runs an asyncio event loop.
    static bool looping() noexcept {
        const auto asyncio = Ref::steal(PyImport_ImportModule("asyncio"));
        const auto loop = asyncio ? Ref::steal(PyObject_CallMethod(asyncio.get(), "_get_running_loop", nullptr)) : Ref();
        PyErr_Clear();
        return loop && loop.get() != Py_None;
    }

    // The text of the raised exception is its type and message, and reading it clears the exception.
    static std::string raised() {
        const auto error = Ref::steal(PyErr_GetRaisedException());

        if (!error) {
            return "an exception without a description";
        }

        const auto text = Ref::steal(PyObject_Str(error.get()));
        const auto utf8 = text ? PyUnicode_AsUTF8(text.get()) : nullptr;
        std::string description = Py_TYPE(error.get())->tp_name;

        if (utf8 != nullptr && *utf8 != '\0') {
            description += ": ";
            description += utf8;
        }

        PyErr_Clear();
        return description;
    }
};

}  // namespace polyglue::python

#endif
