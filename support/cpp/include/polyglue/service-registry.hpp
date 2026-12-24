#ifndef POLYGLUE_SERVICE_REGISTRY_HPP
#define POLYGLUE_SERVICE_REGISTRY_HPP

#include <polyglue/service.h>

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/service-observation.hpp>
#include <polyglue/service-traits.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue {

// Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
class ServiceRegistry {
   public:
    ServiceRegistry() = delete;

    template <typename Interface>
    static void set(const std::shared_ptr<typename detail::ServiceTraits<Interface>::Implementation>& implementation) {
        const auto owner = detail::ServiceTraits<Interface>::bind(detail::Runtime::attachment(), implementation);
        detail::RuntimeCall runtime;
        const auto status = polyglue_service_set(detail::ServiceTraits<Interface>::key(), owner, runtime.details());
        const auto released = polyglue_provider_release(owner, runtime.details());
        runtime.require(status);
        runtime.require(released);
    }

    // The service reaches the current implementation at every call, so it can be obtained before any layer sets it.
    template <typename Interface>
    static std::shared_ptr<Interface> get() {
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_get(detail::ServiceTraits<Interface>::key(), &owner, runtime.details()));
        std::shared_ptr<Interface> service;

        try {
            service = detail::ServiceTraits<Interface>::reference(owner);
        } catch (...) {
            (void)polyglue_provider_release(owner, nullptr);
            throw;
        }

        runtime.require(polyglue_provider_release(owner, runtime.details()));
        return service;
    }

    template <typename Interface>
    static void clear() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_clear(detail::ServiceTraits<Interface>::key(), runtime.details()));
    }

    template <typename Interface>
    static bool contains() {
        std::uint8_t present = 0;
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_contains(detail::ServiceTraits<Interface>::key(), &present, runtime.details()));
        return present != 0;
    }

    // Tells every observer that the service's data changed. Observers read the new values through the service's methods.
    template <typename Interface>
    static void notify() {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_notify(detail::ServiceTraits<Interface>::key(), runtime.details()));
    }

    // The handler runs on the thread that changed the service, after every set, clear and notify, and never twice at the same time.
    template <typename Interface>
    [[nodiscard]] static ServiceObservation observe(std::function<void()> handler) {
        if (!handler) {
            throw RuntimeError(Status::InvalidArgument);
        }

        auto owned = std::make_unique<std::function<void()>>(std::move(handler));
        abi::Notification notification{owned.get(), dispatch, destroy};
        abi::Token observation{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_service_observe(detail::Runtime::attachment(), detail::ServiceTraits<Interface>::key(), &notification, &observation, runtime.details()));
        (void)owned.release();
        return ServiceObservation(observation);
    }

    // Detaches C and C++ from the process runtime: it clears the services they set, ends their observations and waits until the other languages release their objects. Services of other languages keep working, and the references C++ still holds fail with ClosedAttachment.
    // It fails with DrainPending when an object is still held after the time limit. C++ then stays closing, and another call goes on waiting. After a successful close, the next use attaches C++ again.
    static void close(std::chrono::milliseconds timeout) {
        if (timeout < std::chrono::milliseconds::zero()) {
            throw RuntimeError(Status::InvalidArgument);
        }

        detail::RuntimeCall runtime;
        runtime.require(polyglue_runtime_attachment_close(static_cast<std::uint64_t>(timeout.count()), runtime.details()));
    }

    // A handler that throws would carry an exception across the C ABI, so it ends the process instead.
    static void POLYGLUE_CALL dispatch(void* data) noexcept { (*static_cast<std::function<void()>*>(data))(); }

    static void POLYGLUE_CALL destroy(void* data) noexcept { delete static_cast<std::function<void()>*>(data); }
};

}  // namespace polyglue

#endif
