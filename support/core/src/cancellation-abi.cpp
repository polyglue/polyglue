#include <polyglue/cancellation.h>

#include "abi-boundary.hpp"
#include "core-functions.hpp"

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::TicketKind;

polyglue::abi::Status polyglue::CoreFunctions::cancelSourceCreate(polyglue::abi::Token context, polyglue::abi::Token* source) {
    if (!AbiBoundary::emptyTokenOutput(source)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::createCancellation, context, *source);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelSourceToken(polyglue::abi::Token source, polyglue::abi::Token* token) {
    if (!AbiBoundary::emptyTokenOutput(token)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCancellation, source, TicketKind::cancelSource, *token);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelSourceRequest(polyglue::abi::Token source) {
    return AbiBoundary::callRuntime(&Runtime::requestCancellation, source);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelSourceRelease(polyglue::abi::Token source) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, source, TicketKind::cancelSource);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelTokenRetain(polyglue::abi::Token token, polyglue::abi::Token* retained) {
    if (!AbiBoundary::emptyTokenOutput(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCancellation, token, TicketKind::cancelToken, *retained);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelTokenRequested(polyglue::abi::Token token, uint8_t* requested) {
    if (!AbiBoundary::aligned(requested)) {
        return polyglue::Status::InvalidArgument;
    }

    *requested = 0;
    return AbiBoundary::callRuntime(&Runtime::cancellationRequested, token, *requested);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelTokenSubscribe(polyglue::abi::Token token, polyglue::abi::Notification* notification, polyglue::abi::Token* observer) {
    if (!AbiBoundary::aligned(observer) || AbiBoundary::overlaps(observer, sizeof(*observer), notification, sizeof(*notification)) || !AbiBoundary::emptyTokenOutput(observer)) {
        return polyglue::Status::InvalidArgument;
    }

    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::subscribeCancellation, token, *notification, *observer);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelTokenRelease(polyglue::abi::Token token) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, token, TicketKind::cancelToken);
}

polyglue::abi::Status polyglue::CoreFunctions::cancelObserverRelease(polyglue::abi::Token observer) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, observer, TicketKind::cancelObserver);
}
