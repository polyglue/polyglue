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
    ServiceSignal(Attachment* attachment, std::uint32_t key) noexcept : storedAttachment(attachment), storedKey(key) {}

    static void POLYGLUE_CALL dispatch(void* data) noexcept {
        const auto* signal = static_cast<const ServiceSignal*>(data);
        signal->storedAttachment->post(signal->storedKey);
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* signal = static_cast<ServiceSignal*>(data);
        auto* attachment = signal->storedAttachment;
        delete signal;
        attachment->discardPending();
    }

   private:
    Attachment* storedAttachment;
    std::uint32_t storedKey;
};

// The native side of the generated Dart service functions. Dart implementations and observations belong to the isolate's attachment.
class Services {
   public:
    template <typename Table, typename Bind>
    static abi::Status set(Attachment* attachment, std::uint32_t key, const Table& table, Bind bindNative, abi::ServiceKey service) noexcept {
        if (attachment == nullptr) {
            return Status::InvalidArgument;
        }

        const auto scope = attachment->scope();
        abi::Token owner{};
        const auto bound = Provider::bind(attachment, &scope, key, &owner, table, bindNative);

        if (bound != Status::Ok) {
            return bound;
        }

        const auto status = polyglue_service_set(service, owner);
        const auto released = polyglue_provider_release(owner);
        return status != Status::Ok ? status : released;
    }

    static abi::Status observe(Attachment* attachment, std::uint32_t key, abi::ServiceKey service, abi::Token* observation) noexcept {
        if (attachment == nullptr || key == 0 || observation == nullptr) {
            return Status::InvalidArgument;
        }

        if (!attachment->onOwnerThread()) {
            return Status::InvalidState;
        }

        auto* signal = new (std::nothrow) ServiceSignal(attachment, key);

        if (signal == nullptr) {
            return Status::ResourceExhausted;
        }

        attachment->addPending();
        abi::Notification notification{signal, ServiceSignal::dispatch, ServiceSignal::destroy};
        *observation = {};
        const auto status = polyglue_service_observe(attachment->scope(), service, &notification, observation);

        if (status != Status::Ok) {
            delete signal;
            attachment->discardPending();
        }

        return status;
    }

    static abi::Status contains(abi::ServiceKey service, std::uint8_t* present) noexcept {
        return present == nullptr ? Status::InvalidArgument : polyglue_service_contains(service, present);
    }

    static abi::Status get(abi::ServiceKey service, abi::Token* owner) noexcept {
        if (owner == nullptr) {
            return Status::InvalidArgument;
        }

        *owner = {};
        return polyglue_service_get(service, owner);
    }
};

}  // namespace polyglue::dart

#endif
