#ifndef POLYGLUE_SERVICE_REGISTRY_HPP
#define POLYGLUE_SERVICE_REGISTRY_HPP

#include <polyglue/service.h>

#include <exception>
#include <functional>
#include <memory>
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
        const auto owner = detail::ServiceTraits<Interface>::bind(detail::Runtime::context(), implementation);
        const auto status = static_cast<Status>(polyglue_service_set(detail::ServiceTraits<Interface>::key(), owner));
        const auto released = static_cast<Status>(polyglue_provider_release(owner));
        check(status);
        check(released);
    }

    // The service reaches the current implementation at every call, so it can be obtained before any layer sets it.
    template <typename Interface>
    static std::shared_ptr<Interface> get() {
        abi::Token owner{};
        check(static_cast<Status>(polyglue_service_get(detail::ServiceTraits<Interface>::key(), &owner)));
        std::shared_ptr<Interface> service;

        try {
            service = detail::ServiceTraits<Interface>::reference(owner);
        } catch (...) {
            (void)polyglue_provider_release(owner);
            throw;
        }

        check(static_cast<Status>(polyglue_provider_release(owner)));
        return service;
    }

    template <typename Interface>
    static void clear() {
        check(static_cast<Status>(polyglue_service_clear(detail::ServiceTraits<Interface>::key())));
    }

    template <typename Interface>
    static bool contains() {
        std::uint8_t present = 0;
        check(static_cast<Status>(polyglue_service_contains(detail::ServiceTraits<Interface>::key(), &present)));
        return present != 0;
    }

    // Tells every observer that the service's data changed. Observers read the new values through the service's methods.
    template <typename Interface>
    static void notify() {
        check(static_cast<Status>(polyglue_service_notify(detail::ServiceTraits<Interface>::key())));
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
        check(static_cast<Status>(polyglue_service_observe(detail::Runtime::context(), detail::ServiceTraits<Interface>::key(), &notification, &observation)));
        (void)owned.release();
        return ServiceObservation(observation);
    }

   private:
    static void check(Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    // A handler that throws would carry an exception across the C ABI, so it ends the process instead.
    static void POLYGLUE_CALL dispatch(void* data) noexcept { (*static_cast<std::function<void()>*>(data))(); }

    static void POLYGLUE_CALL destroy(void* data) noexcept { delete static_cast<std::function<void()>*>(data); }
};

}  // namespace polyglue

#endif
