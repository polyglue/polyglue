#ifndef POLYGLUE_SERVICE_OBSERVATION_HPP
#define POLYGLUE_SERVICE_OBSERVATION_HPP

#include <polyglue/service.h>
#include <polyglue/status-code.hpp>

#include <exception>
#include <utility>

namespace polyglue {

class ServiceRegistry;

// An observation receives change signals for one service until it is closed or destroyed.
class ServiceObservation {
   public:
    ~ServiceObservation() { close(); }

    ServiceObservation(ServiceObservation&& other) noexcept : storedHandle(std::exchange(other.storedHandle, polyglue_token{})) {}

    ServiceObservation& operator=(ServiceObservation&& other) noexcept {
        if (this != &other) {
            close();
            storedHandle = std::exchange(other.storedHandle, polyglue_token{});
        }

        return *this;
    }

    ServiceObservation(const ServiceObservation&) = delete;
    ServiceObservation& operator=(const ServiceObservation&) = delete;

    // Closing never waits for a running handler, so a handler may close its own observation.
    void close() noexcept {
        if (polyglue_provider_is_empty(storedHandle)) {
            return;
        }

        const auto status = StatusCode::from(polyglue_service_observation_close(std::exchange(storedHandle, polyglue_token{})));

        if (status != Status::Ok) {
            std::terminate();
        }
    }

   private:
    friend class ServiceRegistry;

    explicit ServiceObservation(polyglue_token handle) noexcept : storedHandle(handle) {}

    polyglue_token storedHandle;
};

}  // namespace polyglue

#endif
