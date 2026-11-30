#include <polyglue/cancellation.h>

#include "abi-helpers.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::call_runtime;
using polyglue::abi::empty_token_output;
using polyglue::abi::overlaps;
using polyglue::abi::valid_notification;

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_create(polyglue_token context, polyglue_token* source) {
    if (!empty_token_output(source)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::create_cancellation, context, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_token(polyglue_token source, polyglue_token* token) {
    if (!empty_token_output(token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_cancellation, source, TicketKind::cancel_source, *token);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_request(polyglue_token source) {
    return call_runtime(&Runtime::request_cancellation, source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_source_release(polyglue_token source) {
    return call_runtime(&Runtime::release_cancellation, source, TicketKind::cancel_source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_retain(polyglue_token token, polyglue_token* retained) {
    if (!empty_token_output(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_cancellation, token, TicketKind::cancel_token, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_requested(polyglue_token token, uint8_t* requested) {
    if (!aligned(requested)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *requested = 0;
    return call_runtime(&Runtime::cancellation_requested, token, *requested);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_subscribe(polyglue_token token, polyglue_notification* notification, polyglue_token* observer) {
    if (!aligned(observer) || overlaps(observer, sizeof(*observer), notification, sizeof(*notification)) || !empty_token_output(observer)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!valid_notification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::subscribe_cancellation, token, *notification, *observer);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_token_release(polyglue_token token) {
    return call_runtime(&Runtime::release_cancellation, token, TicketKind::cancel_token);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_cancel_observer_release(polyglue_token observer) {
    return call_runtime(&Runtime::release_cancellation, observer, TicketKind::cancel_observer);
}
