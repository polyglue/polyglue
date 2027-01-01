#ifndef POLYGLUE_PYTHON_CREATOR_HPP
#define POLYGLUE_PYTHON_CREATOR_HPP

#include <Python.h>
#include <polyglue/service.h>

#include <cstdint>
#include <polyglue/failure.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/gil.hpp>
#include <polyglue/python/interface-type.hpp>
#include <polyglue/python/interpreter.hpp>
#include <polyglue/python/loop.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/service-functions.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <string_view>

namespace polyglue::python {

// Creates the Python class that the IDL names for a service when the first call finds its slot empty.
class Creator {
   public:
    static void bind() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_bind_creator(abi::serviceLanguagePython, nullptr, Creator::create, runtime.details()));
    }

   private:
    static abi::Status POLYGLUE_CALL create(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept {
        const std::string_view service(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));

        try {
            create(service, std::string(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size)));
            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(details, detail::Failure::current(service, "create"));
        }
    }

    // Only NotReady leaves the slot empty for a later call, so it is the answer while Python or its event loop does not run.
    static void create(std::string_view service, const std::string& implementation) {
        if (!Interpreter::running()) {
            throw failure(Status::NotReady, service, "Python is not running in this process, so it cannot create " + implementation + " for " + std::string(service) + ". Start Python and import the app before native code uses this service, or set the service in its slot");
        }

        const Gil gil;

        try {
            const auto& interface = InterfaceType::named(service);
            requireLoop(interface, service, implementation);
            const auto separator = implementation.rfind('.');
            const auto module = Raised::require(PyImport_ImportModule(implementation.substr(0, separator).c_str()));
            const auto type = Raised::require(PyObject_GetAttrString(module.get(), implementation.substr(separator + 1).c_str()));
            const auto object = Raised::require(PyObject_CallNoArgs(type.get()));
            ServiceFunctions::store(interface, object.get());
        } catch (const Raised&) {
            const auto type = std::string(PyErr_Occurred() == nullptr ? "Exception" : reinterpret_cast<PyTypeObject*>(PyErr_Occurred())->tp_name);
            const auto error = Error::take(service);
            throw failure(error.status(), service, "Creating " + implementation + " for " + std::string(service) + " failed: " + type + ": " + error.details().message());
        }
    }

    static void requireLoop(const InterfaceType& interface, std::string_view service, const std::string& implementation) {
        if (interface.loops() && !Loop::running()) {
            throw failure(Status::NotReady, service, implementation + " implements operations of " + std::string(service) + " that are async or return streams, so the first call that creates it must come from a thread that runs an asyncio event loop, which then runs them. Call the service from the event loop first, or set it in its slot inside the loop");
        }
    }

    static RuntimeError failure(Status status, std::string_view service, const std::string& message) { return detail::Failure::make(status, service, "create", message); }
};

}  // namespace polyglue::python

#endif
