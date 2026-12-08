#ifndef POLYGLUE_CSHARP_OBSERVATION_HPP
#define POLYGLUE_CSHARP_OBSERVATION_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/csharp-host.hpp>

namespace polyglue::csharp {

// Tells a .NET observation that its service slot changed, on the thread that changed it. The notification retires once, after the last signal, and .NET frees the observation's handle then.
class Observation {
   public:
    explicit Observation(std::intptr_t key) noexcept : storedKey(key) {}

    // Opens an observation of one slot on the process runtime. A failure leaves the handle with .NET, which frees it.
    static polyglue_status open(polyglue_service_key service, std::intptr_t key, polyglue_token* observation) noexcept {
        if (key == 0 || observation == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token context{};
        const auto runtime = polyglue_runtime_context(&context);

        if (runtime != POLYGLUE_OK) {
            return runtime;
        }

        auto* watch = new (std::nothrow) Observation(key);

        if (watch == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_notification notification{watch, Observation::notify, Observation::destroy};
        *observation = {};
        const auto status = polyglue_service_observe(context, service, &notification, observation);

        if (status != POLYGLUE_OK) {
            delete watch;
        }

        return status;
    }

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept {
        Host::signal(static_cast<Observation*>(data)->storedKey);
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* watch = static_cast<Observation*>(data);
        const auto key = watch->storedKey;
        delete watch;
        Host::release(key);
    }

    std::intptr_t storedKey;
};

}  // namespace polyglue::csharp

#endif
