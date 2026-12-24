#ifndef POLYGLUE_PYTHON_CREATORS_HPP
#define POLYGLUE_PYTHON_CREATORS_HPP

#include <Python.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/python-failure.hpp>
#include <polyglue/python-gil.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <string_view>

namespace polyglue::python {

// Creates a Python implementation the IDL names when native code first finds its service slot empty. The glue is part of the app binary, so the creation imports the class itself, under the interpreter lock, on the calling thread.
class Creators {
   public:
    static void declare(abi::ServiceKey key, std::string_view implementation, abi::ServiceFunction create) noexcept {
        polyglue_service_declare_function(key, abi::serviceLanguagePython, {reinterpret_cast<const std::uint8_t*>(implementation.data()), implementation.size()}, create, nullptr, nullptr);
    }

    // The implementation is a module path and a class, and the interface class lives in the generated bindings module of its package.
    static Status create(const char* service, const char* implementation, const char* bindings, const char* interface, bool looped, abi::ErrorDetails** details) noexcept {
        try {
            const std::string name(implementation);

            if (!Interpreter::running()) {
                return fail(Status::NotReady, service, "Python is not running in this process, so it cannot create " + name + " for " + std::string(service) + ". Start Python and import the app before native code uses this service, or set the service in its slot", details);
            }

            const Gil gil;

            // The coroutines of an implementation and the pumps of the streams it returns run on the event loop of the thread that creates it. A thread without one leaves the slot empty, so a later call from the loop creates it.
            if (looped && !Creators::looping()) {
                return fail(Status::NotReady, service, name + " implements operations of " + std::string(service) + " that are async or return streams, so the first call that creates it must come from a thread that runs an asyncio event loop, which then runs them. Call the service from the event loop first, or set it in its slot inside the loop", details);
            }

            const auto separator = name.rfind('.');
            const auto module = Ref::steal(PyImport_ImportModule(name.substr(0, separator).c_str()));
            const auto type = module ? Ref::steal(PyObject_GetAttrString(module.get(), name.substr(separator + 1).c_str())) : Ref();
            const auto instance = type ? Ref::steal(PyObject_CallNoArgs(type.get())) : Ref();

            if (!instance) {
                return fail(Status::ProviderFailed, service, "Creating " + name + " for " + std::string(service) + " failed: " + described(Failure::take()), details);
            }

            const auto contract = Ref::steal(PyImport_ImportModule(bindings));
            const auto expected = contract ? Ref::steal(PyObject_GetAttrString(contract.get(), interface)) : Ref();

            if (!expected) {
                return fail(Status::IncompatibleContract, service, "The generated Python package of " + std::string(service) + " cannot be imported: " + described(Failure::take()), details);
            }

            const auto matches = PyObject_IsInstance(instance.get(), expected.get());

            if (matches != 1) {
                PyErr_Clear();
                return fail(Status::IncompatibleContract, service, name + " does not implement " + std::string(interface) + ", so it cannot be the implementation of " + std::string(service), details);
            }

            const auto slot = Ref::steal(PyObject_GetAttrString(expected.get(), "polyglue_service"));
            const auto set = slot ? Ref::steal(PyObject_CallMethod(slot.get(), "set", "O", instance.get())) : Ref();

            if (!set) {
                const auto failure = Failure::take();
                return fail(failure.status(), service, "Setting " + name + " for " + std::string(service) + " failed: " + described(failure), details);
            }

            return Status::Ok;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

   private:
    static Status fail(Status status, const char* service, const std::string& message, abi::ErrorDetails** details) noexcept {
        const std::string_view operation(service);
        const abi::BytesView phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
        polyglue_error_details_create(status, {reinterpret_cast<const std::uint8_t*>(operation.data()), operation.size()}, phase, {reinterpret_cast<const std::uint8_t*>(message.data()), message.size()}, details);
        return status;
    }

    // Whether this thread runs an asyncio event loop.
    static bool looping() noexcept {
        const auto asyncio = Ref::steal(PyImport_ImportModule("asyncio"));
        const auto loop = asyncio ? Ref::steal(PyObject_CallMethod(asyncio.get(), "_get_running_loop", nullptr)) : Ref();
        PyErr_Clear();
        return loop && loop.get() != Py_None;
    }

    // The type and the text of a failure.
    static std::string described(const Failure& failure) {
        const std::string type(failure.type());
        return failure.text().empty() ? type : type + ": " + std::string(failure.text());
    }
};

}  // namespace polyglue::python

#endif
