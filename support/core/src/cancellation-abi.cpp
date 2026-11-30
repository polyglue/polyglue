#include <polyglue/cancellation.h>

#include "abi-helpers.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::callRuntime;
using polyglue::abi::emptyTokenOutput;
using polyglue::abi::overlaps;
using polyglue::abi::validNotification;

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_create(polyglue_token context, polyglue_token* source) {
    if (!emptyTokenOutput(source)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::createCancellation, context, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_token(polyglue_token source, polyglue_token* token) {
    if (!emptyTokenOutput(token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::retainCancellation, source, TicketKind::cancelSource, *token);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_request(polyglue_token source) {
    return callRuntime(&Runtime::requestCancellation, source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_release(polyglue_token source) {
    return callRuntime(&Runtime::releaseCancellation, source, TicketKind::cancelSource);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_retain(polyglue_token token, polyglue_token* retained) {
    if (!emptyTokenOutput(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::retainCancellation, token, TicketKind::cancelToken, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_requested(polyglue_token token, uint8_t* requested) {
    if (!aligned(requested)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *requested = 0;
    return callRuntime(&Runtime::cancellationRequested, token, *requested);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_subscribe(polyglue_token token, polyglue_notification* notification, polyglue_token* observer) {
    if (!aligned(observer) || overlaps(observer, sizeof(*observer), notification, sizeof(*notification)) || !emptyTokenOutput(observer)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!validNotification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return callRuntime(&Runtime::subscribeCancellation, token, *notification, *observer);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_release(polyglue_token token) {
    return callRuntime(&Runtime::releaseCancellation, token, TicketKind::cancelToken);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_observer_release(polyglue_token observer) {
    return callRuntime(&Runtime::releaseCancellation, observer, TicketKind::cancelObserver);
}
