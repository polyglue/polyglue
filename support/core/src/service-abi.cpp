#include <polyglue/service.h>

#include <new>
#include <string>
#include <utility>

#include "abi-boundary.hpp"
#include "core-functions.hpp"
#include "native-attachment.hpp"
#include "service-declarations.hpp"
#include "service-key-reader.hpp"

polyglue::abi::Status polyglue::CoreFunctions::runtimeContext(polyglue::abi::Token* context) {
    if (!polyglue::AbiBoundary::aligned(context)) {
        return polyglue::Status::InvalidArgument;
    }

    *context = {};
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::processContext, *context);
}

polyglue::abi::Status polyglue::CoreFunctions::runtimeAttachment(polyglue::abi::Token* attachment) {
    if (!polyglue::AbiBoundary::aligned(attachment)) {
        return polyglue::Status::InvalidArgument;
    }

    *attachment = {};
    return polyglue::NativeAttachment::instance().scope(nullptr, *attachment);
}

polyglue::abi::Status polyglue::CoreFunctions::runtimeAttachmentClose(uint64_t timeoutMilliseconds) {
    return polyglue::NativeAttachment::instance().close(timeoutMilliseconds);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceSet(polyglue::abi::ServiceKey key, polyglue::abi::Token provider) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::setService, service, provider);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceClear(polyglue::abi::ServiceKey key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::clearService, service);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceGet(polyglue::abi::ServiceKey key, polyglue::abi::Token* owner) {
    if (!polyglue::AbiBoundary::aligned(owner)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::getService, service, *owner);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceContains(polyglue::abi::ServiceKey key, uint8_t* present) {
    if (!polyglue::AbiBoundary::aligned(present)) {
        return polyglue::Status::InvalidArgument;
    }

    *present = 0;
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::containsService, service, *present);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceNotify(polyglue::abi::ServiceKey key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::notifyService, service);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceObserve(polyglue::abi::Token scope, polyglue::abi::ServiceKey key, polyglue::abi::Notification* notification, polyglue::abi::Token* observation) {
    if (!polyglue::AbiBoundary::aligned(observation) || polyglue::AbiBoundary::overlaps(observation, sizeof(*observation), notification, sizeof(*notification)) || !polyglue::AbiBoundary::emptyTokenOutput(observation)) {
        return polyglue::Status::InvalidArgument;
    }

    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::observeService, scope, service, *notification, *observation);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceObservationClose(polyglue::abi::Token observation) {
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::closeObservation, observation);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceDeclare(polyglue::abi::ServiceKey key, uint32_t language, polyglue::abi::BytesView implementation) {
    return polyglue::CoreFunctions::serviceDeclareFunction(key, language, implementation, nullptr, nullptr);
}

polyglue::abi::Status polyglue::CoreFunctions::serviceDeclareFunction(polyglue::abi::ServiceKey key, uint32_t language, polyglue::abi::BytesView implementation, polyglue::abi::ServiceFunction create, polyglue::abi::ServiceDispatch dispatch) {
    if (implementation.data == nullptr || implementation.size == 0 || implementation.size > polyglue::abi::maxServiceIdentityBytes) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    try {
        std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
        return polyglue::ServiceDeclarations::instance().declare(service, language, std::move(name), create, dispatch);
    } catch (const std::bad_alloc&) {
        return polyglue::Status::ResourceExhausted;
    } catch (...) {
        return polyglue::Status::InternalError;
    }
}

polyglue::abi::Status polyglue::CoreFunctions::serviceBindCreator(uint32_t language, void* host, polyglue::abi::ServiceCreator create) {
    try {
        return polyglue::ServiceDeclarations::instance().bind(language, host, create);
    } catch (const std::bad_alloc&) {
        return polyglue::Status::ResourceExhausted;
    } catch (...) {
        return polyglue::Status::InternalError;
    }
}

polyglue::abi::Status polyglue::CoreFunctions::serviceResetCreation(polyglue::abi::ServiceKey key) {
    polyglue::ServiceKey service;
    const auto status = polyglue::ServiceKeyReader::read(key, service);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    try {
        return polyglue::ServiceDeclarations::instance().reset(service);
    } catch (...) {
        return polyglue::Status::InternalError;
    }
}
