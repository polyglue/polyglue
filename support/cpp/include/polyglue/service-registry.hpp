#ifndef POLYGLUE_SERVICE_REGISTRY_HPP
#define POLYGLUE_SERVICE_REGISTRY_HPP

#include <polyglue/service.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <polyglue/object.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue {

// Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
class ServiceRegistry {
   public:
    ServiceRegistry() = delete;

    template <typename Interface>
    static void set(const std::shared_ptr<Interface>& implementation) {
        const auto owner = detail::Object<Interface>::bind(implementation);
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_set(detail::Object<Interface>::key(), owner.token(), runtime.details()));
    }

    // The service reaches the current implementation at every call, so it can be obtained before any layer sets it.
    template <typename Interface>
    static std::shared_ptr<Interface> get() {
        return detail::Object<Interface>::service(detail::Runtime::attachment());
    }

    template <typename Interface>
    static void clear() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_clear(detail::Object<Interface>::key(), runtime.details()));
    }

    template <typename Interface>
    static bool contains() {
        std::uint8_t present = 0;
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_contains(detail::Object<Interface>::key(), &present, runtime.details()));
        return present != 0;
    }

    // Detaches C and C++ from the process runtime: it clears the services they set and waits until the other languages release their objects. Services of other languages keep working, and the references C++ still holds fail with ClosedAttachment.
    // It fails with DrainPending when an object is still held after the time limit. C++ then stays closing, and another call goes on waiting. After a successful close, the next use attaches C++ again.
    static void close(std::chrono::milliseconds timeout) {
        if (timeout < std::chrono::milliseconds::zero()) {
            throw RuntimeError(Status::InvalidArgument);
        }

        detail::RuntimeCall runtime;
        runtime.require(polyglue_runtime_attachment_close(static_cast<std::uint64_t>(timeout.count()), runtime.details()));
    }
};

}  // namespace polyglue

#endif
