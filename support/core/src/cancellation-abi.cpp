#include <polyglue/cancellation.h>

#include "abi-helpers.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::call_runtime;
using polyglue::abi::empty_token_output;
using polyglue::abi::overlaps;
using polyglue::abi::valid_notification;

extern "C" pg_status PG_CALL pg_cancel_source_create(pg_token context, pg_token* source) {
    if (!empty_token_output(source)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::create_cancellation, context, *source);
}

extern "C" pg_status PG_CALL pg_cancel_source_token(pg_token source, pg_token* token) {
    if (!empty_token_output(token)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_cancellation, source, TicketKind::cancel_source, *token);
}

extern "C" pg_status PG_CALL pg_cancel_source_request(pg_token source) {
    return call_runtime(&Runtime::request_cancellation, source);
}

extern "C" pg_status PG_CALL pg_cancel_source_release(pg_token source) {
    return call_runtime(&Runtime::release_cancellation, source, TicketKind::cancel_source);
}

extern "C" pg_status PG_CALL pg_cancel_token_retain(pg_token token, pg_token* retained) {
    if (!empty_token_output(retained)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_cancellation, token, TicketKind::cancel_token, *retained);
}

extern "C" pg_status PG_CALL pg_cancel_token_requested(pg_token token, uint8_t* requested) {
    if (!aligned(requested)) {
        return PG_INVALID_ARGUMENT;
    }

    *requested = 0;
    return call_runtime(&Runtime::cancellation_requested, token, *requested);
}

extern "C" pg_status PG_CALL pg_cancel_token_subscribe(pg_token token, pg_notification* notification, pg_token* observer) {
    if (!aligned(observer) || overlaps(observer, sizeof(*observer), notification, sizeof(*notification)) || !empty_token_output(observer)) {
        return PG_INVALID_ARGUMENT;
    }

    if (!valid_notification(notification)) {
        return PG_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::subscribe_cancellation, token, *notification, *observer);
}

extern "C" pg_status PG_CALL pg_cancel_token_release(pg_token token) {
    return call_runtime(&Runtime::release_cancellation, token, TicketKind::cancel_token);
}

extern "C" pg_status PG_CALL pg_cancel_observer_release(pg_token observer) {
    return call_runtime(&Runtime::release_cancellation, observer, TicketKind::cancel_observer);
}
