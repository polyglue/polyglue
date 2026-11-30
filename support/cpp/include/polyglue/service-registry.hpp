#ifndef POLYGLUE_SERVICE_REGISTRY_HPP
#define POLYGLUE_SERVICE_REGISTRY_HPP

#include <polyglue/registry.h>

#include <exception>
#include <memory>
#include <polyglue/context-reference.hpp>
#include <polyglue/lookup-mode.hpp>
#include <polyglue/registration-policy.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registration.hpp>
#include <polyglue/service-traits.hpp>
#include <utility>

namespace polyglue {

// A registry maps each interface to the implementation registered for it, so one layer can find a service another layer provides.
class ServiceRegistry {
   public:
    static ServiceRegistry global() {
        polyglue_token handle{};
        check(polyglue_registry_global(&handle));
        return ServiceRegistry(handle);
    }

    static ServiceRegistry of(polyglue_token scope) {
        polyglue_token handle{};
        check(polyglue_registry_default(scope, &handle));
        return ServiceRegistry(handle);
    }

    static ServiceRegistry create(polyglue_token scope) {
        polyglue_token handle{};
        check(polyglue_registry_create(scope, &handle));
        return ServiceRegistry(handle);
    }

    ~ServiceRegistry() { release(); }

    ServiceRegistry(ServiceRegistry&& other) noexcept : stored_handle(std::exchange(other.stored_handle, polyglue_token{})) {}

    ServiceRegistry& operator=(ServiceRegistry&& other) noexcept {
        if (this != &other) {
            release();
            stored_handle = std::exchange(other.stored_handle, polyglue_token{});
        }

        return *this;
    }

    ServiceRegistry(const ServiceRegistry&) = delete;
    ServiceRegistry& operator=(const ServiceRegistry&) = delete;

    template <typename Interface>
    [[nodiscard]] ServiceRegistration registerService(std::shared_ptr<typename ServiceTraits<Interface>::Implementation> implementation, RegistrationPolicy policy = RegistrationPolicy::Reject) {
        const ContextReference scope(stored_handle);
        const auto owner = ServiceTraits<Interface>::bind(scope.token(), implementation);
        polyglue_token registration{};
        const auto status = polyglue_registry_register(stored_handle, ServiceTraits<Interface>::key(), owner, static_cast<std::uint32_t>(policy), &registration);
        const auto released = polyglue_provider_release(owner);
        check(status);
        ServiceRegistration result(registration);
        check(released);
        return result;
    }

    // A fixed lookup keeps the provider registered at this moment, and a dynamic lookup follows the active registration on every call.
    template <typename Interface>
    std::shared_ptr<Interface> get(LookupMode mode = LookupMode::Fixed) const {
        polyglue_token owner{};
        check(polyglue_registry_get(stored_handle, ServiceTraits<Interface>::key(), static_cast<std::uint32_t>(mode), &owner));
        std::shared_ptr<Interface> service;

        try {
            service = mode == LookupMode::Dynamic ? ServiceTraits<Interface>::dynamic(owner) : ServiceTraits<Interface>::fixed(owner);
        } catch (...) {
            (void)polyglue_provider_release(owner);
            throw;
        }

        check(polyglue_provider_release(owner));
        return service;
    }

    // The answer is a snapshot and never reserves the interface for a later registration.
    template <typename Interface>
    bool contains() const {
        std::uint8_t present = 0;
        check(polyglue_registry_contains(stored_handle, ServiceTraits<Interface>::key(), &present));
        return present != 0;
    }

    void close() { check(polyglue_registry_close(stored_handle)); }

    polyglue_token token() const noexcept { return stored_handle; }

   private:
    explicit ServiceRegistry(polyglue_token handle) noexcept : stored_handle(handle) {}

    static void check(polyglue_status status) {
        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    // After the context has been released the handle is already stale.
    void release() noexcept {
        if (polyglue_provider_is_empty(stored_handle)) {
            return;
        }

        const auto status = polyglue_registry_release(stored_handle);

        if (status != POLYGLUE_OK && status != POLYGLUE_STALE_HANDLE) {
            std::terminate();
        }

        stored_handle = {};
    }

    polyglue_token stored_handle;
};

}  // namespace polyglue

#endif
