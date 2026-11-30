#ifndef POLYGLUE_DART_SERVICES_HPP
#define POLYGLUE_DART_SERVICES_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/dart-provider.hpp>

namespace polyglue::dart {

// Posts the change signals of one service slot to the isolate that observes it.
class ServiceSignal {
   public:
    ServiceSignal(Attachment* attachment, std::uint32_t key) noexcept : stored_attachment(attachment), stored_key(key) {}

    static void POLYGLUE_CALL dispatch(void* data) noexcept {
        const auto* signal = static_cast<const ServiceSignal*>(data);
        signal->stored_attachment->post(signal->stored_key);
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* signal = static_cast<ServiceSignal*>(data);
        auto* attachment = signal->stored_attachment;
        delete signal;
        attachment->discard_pending();
    }

   private:
    Attachment* stored_attachment;
    std::uint32_t stored_key;
};

// The native side of the generated Dart service functions. Dart implementations and observations belong to the isolate's attachment.
class Services {
   public:
    template <typename Table, typename Bind>
    static polyglue_status set(Attachment* attachment, std::uint32_t key, const Table& table, Bind bind_native, polyglue_service_key service) noexcept {
        if (attachment == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto scope = attachment->scope();
        polyglue_token owner{};
        const auto bound = bind(attachment, &scope, key, &owner, table, bind_native);

        if (bound != POLYGLUE_OK) {
            return bound;
        }

        const auto status = polyglue_service_set(service, owner);
        const auto released = polyglue_provider_release(owner);
        return status != POLYGLUE_OK ? status : released;
    }

    static polyglue_status observe(Attachment* attachment, std::uint32_t key, polyglue_service_key service, polyglue_token* observation) noexcept {
        if (attachment == nullptr || key == 0 || observation == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (!attachment->on_owner_thread()) {
            return POLYGLUE_INVALID_STATE;
        }

        auto* signal = new (std::nothrow) ServiceSignal(attachment, key);

        if (signal == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        attachment->add_pending();
        polyglue_notification notification{signal, ServiceSignal::dispatch, ServiceSignal::destroy};
        *observation = {};
        const auto status = polyglue_service_observe(attachment->scope(), service, &notification, observation);

        if (status != POLYGLUE_OK) {
            delete signal;
            attachment->discard_pending();
        }

        return status;
    }

    static polyglue_status contains(polyglue_service_key service, std::uint8_t* present) noexcept {
        return present == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_contains(service, present);
    }

    static polyglue_status get(polyglue_service_key service, polyglue_token* owner) noexcept {
        if (owner == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        *owner = {};
        return polyglue_service_get(service, owner);
    }
};

}  // namespace polyglue::dart

#endif
