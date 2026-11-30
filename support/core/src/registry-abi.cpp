#include <polyglue/registry.h>

#include "abi-helpers.hpp"
#include "service-key-reader.hpp"

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_select_default(polyglue_token scope, polyglue_token* selection) {
    if (!polyglue::abi::aligned(selection)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *selection = {};
    return polyglue::abi::call_runtime(&polyglue::Runtime::select_default, scope, *selection);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_clear_default(polyglue_token selection) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::clear_default, selection);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_global(polyglue_token* registry) {
    if (!polyglue::abi::aligned(registry)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *registry = {};
    return polyglue::abi::call_runtime(&polyglue::Runtime::global_registry, *registry);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_default(polyglue_token scope, polyglue_token* registry) {
    if (!polyglue::abi::aligned(registry)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *registry = {};
    return polyglue::abi::call_runtime(&polyglue::Runtime::default_registry, scope, *registry);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_create(polyglue_token scope, polyglue_token* registry) {
    if (!polyglue::abi::aligned(registry)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *registry = {};
    return polyglue::abi::call_runtime(&polyglue::Runtime::create_registry, scope, *registry);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_close(polyglue_token registry) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::close_registry, registry);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_release(polyglue_token registry) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::release_registry, registry);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_register(polyglue_token registry, polyglue_service_key key, polyglue_token provider, uint32_t policy, polyglue_token* registration) {
    if (!polyglue::abi::aligned(registration)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *registration = {};

    if (policy > POLYGLUE_REGISTRATION_SCOPED_OVERRIDE) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::register_service, registry, service, provider, policy, *registration);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_unregister(polyglue_token registration) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::unregister_service, registration);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registration_release(polyglue_token registration) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::release_registration, registration);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_get(polyglue_token registry, polyglue_service_key key, uint32_t mode, polyglue_token* owner) {
    if (!polyglue::abi::aligned(owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *owner = {};

    if (mode > POLYGLUE_LOOKUP_DYNAMIC) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::get_service, registry, service, mode, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_registry_contains(polyglue_token registry, polyglue_service_key key, uint8_t* present) {
    if (!polyglue::abi::aligned(present)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *present = 0;
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::contains_service, registry, service, *present);
}
