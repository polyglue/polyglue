#ifndef POLYGLUE_SERVICE_REGISTRATION_HPP
#define POLYGLUE_SERVICE_REGISTRATION_HPP

#include <polyglue/registry.h>

#include <exception>
#include <polyglue/runtime-error.hpp>
#include <utility>

namespace polyglue {

// A registration keeps its service discoverable until it is unregistered or destroyed.
class ServiceRegistration {
   public:
    explicit ServiceRegistration(polyglue_token token) noexcept : stored_token(token) {}

    ~ServiceRegistration() { release(); }

    ServiceRegistration(ServiceRegistration&& other) noexcept : stored_token(std::exchange(other.stored_token, polyglue_token{})) {}

    ServiceRegistration& operator=(ServiceRegistration&& other) noexcept {
        if (this != &other) {
            release();
            stored_token = std::exchange(other.stored_token, polyglue_token{});
        }

        return *this;
    }

    ServiceRegistration(const ServiceRegistration&) = delete;
    ServiceRegistration& operator=(const ServiceRegistration&) = delete;

    // Removing a registration twice changes nothing.
    void unregister() {
        const auto status = polyglue_registry_unregister(stored_token);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

   private:
    // After the context has shut down and been released, the registration is already gone and its control is stale.
    void release() noexcept {
        if (polyglue_provider_is_empty(stored_token)) {
            return;
        }

        const auto status = polyglue_registration_release(stored_token);

        if (status != POLYGLUE_OK && status != POLYGLUE_STALE_HANDLE) {
            std::terminate();
        }

        stored_token = {};
    }

    polyglue_token stored_token;
};

}  // namespace polyglue

#endif
