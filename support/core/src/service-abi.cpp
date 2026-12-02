#include <polyglue/service.h>

#include <new>
#include <string>
#include <utility>

#include "abi-boundary.hpp"
#include "service-declarations.hpp"
#include "service-key-reader.hpp"

extern "C" polyglue_status POLYGLUE_CALL polyglue_runtime_context(polyglue_token* context) {
    if (!polyglue::AbiBoundary::aligned(context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *context = {};
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::processContext, *context);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_set(polyglue_service_key key, polyglue_token provider) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::setService, service, provider);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_clear(polyglue_service_key key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::clearService, service);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_get(polyglue_service_key key, polyglue_token* owner) {
    if (!polyglue::AbiBoundary::aligned(owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *owner = {};
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::getService, service, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_contains(polyglue_service_key key, uint8_t* present) {
    if (!polyglue::AbiBoundary::aligned(present)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *present = 0;
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::containsService, service, *present);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_notify(polyglue_service_key key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::notifyService, service);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_observe(polyglue_token scope, polyglue_service_key key, polyglue_notification* notification, polyglue_token* observation) {
    if (!polyglue::AbiBoundary::aligned(observation) || polyglue::AbiBoundary::overlaps(observation, sizeof(*observation), notification, sizeof(*notification)) || !polyglue::AbiBoundary::emptyTokenOutput(observation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::observeService, scope, service, *notification, *observation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_observation_close(polyglue_token observation) {
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::closeObservation, observation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_declare(polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation) {
    return polyglue_service_declare_function(key, language, implementation, nullptr);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_declare_function(polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation, polyglue_service_function create) {
    if (implementation.data == nullptr || implementation.size == 0 || implementation.size > POLYGLUE_MAX_SERVICE_IDENTITY_BYTES) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    try {
        std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
        return polyglue::StatusCode::code(polyglue::ServiceDeclarations::instance().declare(service, language, std::move(name), create));
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_bind_creator(uint32_t language, void* host, polyglue_service_creator create) {
    try {
        return polyglue::StatusCode::code(polyglue::ServiceDeclarations::instance().bind(language, host, create));
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_service_reset_creation(polyglue_service_key key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return polyglue::StatusCode::code(status);
    }

    try {
        return polyglue::StatusCode::code(polyglue::ServiceDeclarations::instance().reset(service));
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
