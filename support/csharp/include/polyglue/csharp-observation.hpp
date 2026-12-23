#ifndef POLYGLUE_CSHARP_OBSERVATION_HPP
#define POLYGLUE_CSHARP_OBSERVATION_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/csharp-attachment.hpp>
#include <polyglue/csharp-host.hpp>

namespace polyglue::csharp {

// Tells a .NET observation that its service slot changed, on the thread that changed it. The notification retires once, after the last signal, and .NET frees the observation's handle then.
class Observation {
   public:
    explicit Observation(std::intptr_t key) noexcept : storedKey(key) {}

    // Opens an observation of one slot in the attachment of .NET. A failure leaves the handle with .NET, which frees it.
    static abi::Status open(abi::ServiceKey service, std::intptr_t key, abi::Token* observation) noexcept {
        if (key == 0 || observation == nullptr) {
            return Status::InvalidArgument;
        }

        abi::Token scope{};
        const auto opened = Attachment::scope(scope);

        if (opened != Status::Ok) {
            return opened;
        }

        auto* watch = new (std::nothrow) Observation(key);

        if (watch == nullptr) {
            return Status::ResourceExhausted;
        }

        abi::Notification notification{watch, Observation::notify, Observation::destroy};
        *observation = {};
        const auto status = polyglue_service_observe(scope, service, &notification, observation, nullptr);

        if (status != Status::Ok) {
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
