#include <polyglue/cancellation.h>

#include "abi-boundary.hpp"

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::TicketKind;

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_create(polyglue_token context, polyglue_token* source) {
    if (!AbiBoundary::emptyTokenOutput(source)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::createCancellation, context, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_token(polyglue_token source, polyglue_token* token) {
    if (!AbiBoundary::emptyTokenOutput(token)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCancellation, source, TicketKind::cancelSource, *token);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_request(polyglue_token source) {
    return AbiBoundary::callRuntime(&Runtime::requestCancellation, source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_release(polyglue_token source) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, source, TicketKind::cancelSource);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_retain(polyglue_token token, polyglue_token* retained) {
    if (!AbiBoundary::emptyTokenOutput(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCancellation, token, TicketKind::cancelToken, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_requested(polyglue_token token, uint8_t* requested) {
    if (!AbiBoundary::aligned(requested)) {
        return polyglue::Status::InvalidArgument;
    }

    *requested = 0;
    return AbiBoundary::callRuntime(&Runtime::cancellationRequested, token, *requested);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_subscribe(polyglue_token token, polyglue_notification* notification, polyglue_token* observer) {
    if (!AbiBoundary::aligned(observer) || AbiBoundary::overlaps(observer, sizeof(*observer), notification, sizeof(*notification)) || !AbiBoundary::emptyTokenOutput(observer)) {
        return polyglue::Status::InvalidArgument;
    }

    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::subscribeCancellation, token, *notification, *observer);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_release(polyglue_token token) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, token, TicketKind::cancelToken);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_observer_release(polyglue_token observer) {
    return AbiBoundary::callRuntime(&Runtime::releaseCancellation, observer, TicketKind::cancelObserver);
}
