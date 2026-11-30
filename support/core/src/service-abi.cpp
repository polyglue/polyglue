#include <polyglue/service.h>

#include "abi-helpers.hpp"
#include "service-key-reader.hpp"

extern "C" polyglue_status POLYGLUE_CALL polyglue_runtime_context(polyglue_token* context) {
    if (!polyglue::abi::aligned(context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *context = {};
    return polyglue::abi::call_runtime(&polyglue::Runtime::process_context, *context);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_set(polyglue_service_key key, polyglue_token provider) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::set_service, service, provider);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_clear(polyglue_service_key key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::clear_service, service);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_get(polyglue_service_key key, polyglue_token* owner) {
    if (!polyglue::abi::aligned(owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *owner = {};
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::get_service, service, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_contains(polyglue_service_key key, uint8_t* present) {
    if (!polyglue::abi::aligned(present)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *present = 0;
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::contains_service, service, *present);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_notify(polyglue_service_key key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::notify_service, service);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_observe(polyglue_token scope, polyglue_service_key key, polyglue_notification* notification, polyglue_token* observation) {
    if (!polyglue::abi::aligned(observation) || polyglue::abi::overlaps(observation, sizeof(*observation), notification, sizeof(*notification)) || !polyglue::abi::empty_token_output(observation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!polyglue::abi::valid_notification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::observe_service, scope, service, *notification, *observation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_observation_close(polyglue_token observation) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::close_observation, observation);
}
