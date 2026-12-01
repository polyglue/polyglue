#ifndef POLYGLUE_WASM_SERVICES_HPP
#define POLYGLUE_WASM_SERVICES_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <new>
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

// The native side of the generated JavaScript service functions. JavaScript implementations bind in the process runtime.
class Services {
   public:
    template <typename Table, typename Bind>
    static polyglue_status set(std::uint32_t key, const Table& table, Bind attach, polyglue_service_key service) noexcept {
        polyglue_token owner{};
        auto status = bind(key, table, attach, owner);

        if (status != POLYGLUE_OK) {
            return status;
        }

        status = polyglue_service_set(service, owner);
        const auto released = polyglue_provider_release(owner);
        return status != POLYGLUE_OK ? status : released;
    }

    // Binds a JavaScript implementation that a call passes as an interface argument. JavaScript owns the returned reference and releases it when the call ends.
    template <typename Table, typename Bind>
    static polyglue_status lend(std::uint32_t key, const Table& table, Bind attach, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(polyglue_token))) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token owner{};
        const auto status = bind(key, table, attach, owner);

        if (status == POLYGLUE_OK) {
            Values::writeToken(output, owner);
        }

        return status;
    }

    static polyglue_status get(polyglue_service_key service, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(polyglue_token))) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token owner{};
        const auto status = polyglue_service_get(service, &owner);

        if (status == POLYGLUE_OK) {
            Values::writeToken(output, owner);
        }

        return status;
    }

    static polyglue_status contains(polyglue_service_key service, std::uint32_t output) noexcept {
        if (!Values::valid(output, sizeof(std::uint8_t))) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return polyglue_service_contains(service, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(output)));
    }

    static polyglue_status observe(std::uint32_t key, polyglue_service_key service, std::uint32_t output) noexcept {
        polyglue_token context{};

        if (key == 0 || !Values::valid(output, sizeof(polyglue_token))) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        auto status = polyglue_runtime_context(&context);

        if (status != POLYGLUE_OK) {
            return status;
        }

        auto* signal = new (std::nothrow) ServiceSignal(key);

        if (signal == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_notification notification{signal, ServiceSignal::dispatch, ServiceSignal::destroy};
        polyglue_token observation{};
        status = polyglue_service_observe(context, service, &notification, &observation);

        if (status != POLYGLUE_OK) {
            delete signal;
            return status;
        }

        Values::writeToken(output, observation);
        return POLYGLUE_OK;
    }

   private:
    template <typename Table, typename Bind>
    static polyglue_status bind(std::uint32_t key, const Table& table, Bind attach, polyglue_token& owner) noexcept {
        polyglue_token context{};
        const auto status = polyglue_runtime_context(&context);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (key == 0) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        auto* provider = new (std::nothrow) Provider(key);

        if (provider == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto attached = attach(context, &table, provider, Provider::destroy, &owner);

        if (attached != POLYGLUE_OK) {
            delete provider;
        }

        return attached;
    }
};

}  // namespace polyglue::wasm

#endif
