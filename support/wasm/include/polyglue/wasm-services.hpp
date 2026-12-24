#ifndef POLYGLUE_WASM_SERVICES_HPP
#define POLYGLUE_WASM_SERVICES_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/wasm-host.hpp>
#include <polyglue/wasm-provider.hpp>
#include <polyglue/wasm-values.hpp>

namespace polyglue::wasm {

// Forwards the change signals of one service slot to the JavaScript listener registered under a key.
class ServiceSignal {
   public:
    explicit ServiceSignal(std::uint32_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL dispatch(void* data) noexcept;

    static void POLYGLUE_CALL destroy(void* data) noexcept { delete static_cast<ServiceSignal*>(data); }

   private:
    std::uint32_t storedKey;
};

// The native side of the generated JavaScript service functions. JavaScript implementations bind in the attachment of JavaScript.
class Services {
   public:
    template <typename Table, typename Bind>
    static abi::Status set(std::uint32_t key, const Table& table, Bind attach, abi::ServiceKey service) noexcept {
        abi::Token owner{};
        auto status = bind(key, table, attach, owner);

        if (status != Status::Ok) {
            return status;
        }

        status = polyglue_service_set(service, owner, nullptr);
        const auto released = polyglue_provider_release(owner, nullptr);
        return status != Status::Ok ? status : released;
    }

    // Binds a JavaScript implementation that a call passes as an interface argument. JavaScript owns the returned reference and releases it when the call ends.
    template <typename Table, typename Bind>
    static abi::Status lend(std::uint32_t key, const Table& table, Bind attach, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(abi::Token))) {
            return Status::InvalidArgument;
        }

        abi::Token owner{};
        const auto status = bind(key, table, attach, owner);

        if (status == Status::Ok) {
            Values::writeToken(output, owner);
        }

        return status;
    }

    static abi::Status get(abi::ServiceKey service, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(abi::Token))) {
            return Status::InvalidArgument;
        }

        abi::Token owner{};
        const auto status = polyglue_service_get(service, &owner, nullptr);

        if (status == Status::Ok) {
            Values::writeToken(output, owner);
        }

        return status;
    }

    static abi::Status contains(abi::ServiceKey service, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(std::uint8_t))) {
            return Status::InvalidArgument;
        }

        return polyglue_service_contains(service, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(output)), nullptr);
    }

    // Identifies the implementation a slot holds by the address of its provider, or answers zero for an empty slot. An admitted call would create the implementation the IDL names, so an empty slot is never entered.
    static std::uint32_t holder(abi::ServiceKey service) noexcept {
        std::uint8_t present = 0;

        if (polyglue_service_contains(service, &present, nullptr) != Status::Ok || present == 0) {
            return 0;
        }

        abi::Token owner{};

        if (polyglue_service_get(service, &owner, nullptr) != Status::Ok) {
            return 0;
        }

        abi::ProviderCall call{};
        std::uint32_t address = 0;

        if (polyglue_provider_enter(owner, service.contract, service.tableSize, &call, nullptr) == Status::Ok) {
            address = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(call.cookie));
            (void)polyglue_provider_leave(call.pin, nullptr);
        }

        (void)polyglue_provider_release(owner, nullptr);
        return address;
    }

    static abi::Status observe(std::uint32_t key, abi::ServiceKey service, std::uint32_t output) noexcept {
        abi::Token scope{};

        if (key == 0 || !Values::valid(output, sizeof(abi::Token))) {
            return Status::InvalidArgument;
        }

        auto status = static_cast<abi::Status>(Host::scope(scope));

        if (status != Status::Ok) {
            return status;
        }

        auto* signal = new (std::nothrow) ServiceSignal(key);

        if (signal == nullptr) {
            return Status::ResourceExhausted;
        }

        abi::Notification notification{signal, ServiceSignal::dispatch, ServiceSignal::destroy};
        abi::Token observation{};
        status = polyglue_service_observe(scope, service, &notification, &observation, nullptr);

        if (status != Status::Ok) {
            delete signal;
            return status;
        }

        Values::writeToken(output, observation);
        return Status::Ok;
    }

   private:
    template <typename Table, typename Bind>
    static abi::Status bind(std::uint32_t key, const Table& table, Bind attach, abi::Token& owner) noexcept {
        abi::Token scope{};
        const auto status = static_cast<abi::Status>(Host::scope(scope));

        if (status != Status::Ok) {
            return status;
        }

        if (key == 0) {
            return Status::InvalidArgument;
        }

        auto* provider = new (std::nothrow) Provider(key);

        if (provider == nullptr) {
            return Status::ResourceExhausted;
        }

        const auto attached = attach(scope, &table, provider, Provider::destroy, &owner);

        if (attached != Status::Ok) {
            delete provider;
        }

        return attached;
    }
};

}  // namespace polyglue::wasm

#endif
