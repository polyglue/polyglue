#ifndef POLYGLUE_STREAM_H
#define POLYGLUE_STREAM_H

#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_STREAM_DEFAULT_CAPACITY 16u
#define POLYGLUE_STREAM_MAX_CAPACITY 65536u
#define POLYGLUE_STREAM_ITEM 1u
#define POLYGLUE_STREAM_END 2u

typedef struct polyglue_stream_event {
    uint32_t kind;
    polyglue_status status;
    polyglue_async_payload item;
} polyglue_stream_event;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_create(polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_subscribe(polyglue_token source, polyglue_token* subscription, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_request(polyglue_token subscription, uint64_t count, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_watch(polyglue_token subscription, polyglue_notification* notification, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, polyglue_stream_event* event, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_cancel(polyglue_token subscription, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, polyglue_async_payload* item, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_producer_watch(polyglue_token producer, polyglue_notification* notification, polyglue_error_details** details);
/* Signals once when the reader cancels or an unread source is released, and at once when that already happened, so a producer that waits for its own source can stop. It signals before the producer watch of the same cancellation. An ended stream refuses the watch and drops an armed one without a signal. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_producer_cancel_watch(polyglue_token producer, polyglue_notification* notification, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_end(polyglue_token producer, polyglue_status status, polyglue_error_details** details);
/* Ends a stream with owned error details whose code is the failure status. The call takes the details in every case, including when it fails. The end event's item points to them until the event is cleared. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_fail(polyglue_token producer, polyglue_error_details* failure, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_release(polyglue_token ticket, polyglue_error_details** details);

/* A stream source returned by a call moves to the caller, because a source ticket cannot be retained. */
static inline polyglue_status polyglue_stream_adopt(polyglue_token source, polyglue_token* owner) {
    *owner = source;
    return POLYGLUE_OK;
}

static inline void polyglue_stream_clear(polyglue_token* ticket) {
    if (!polyglue_provider_is_empty(*ticket)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_stream_release(*ticket, NULL);
        *ticket = empty;
    }
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using StreamEvent = polyglue_stream_event;
inline constexpr auto streamDefaultCapacity = POLYGLUE_STREAM_DEFAULT_CAPACITY;
inline constexpr auto streamMaxCapacity = POLYGLUE_STREAM_MAX_CAPACITY;
inline constexpr auto streamItem = POLYGLUE_STREAM_ITEM;
inline constexpr auto streamEnd = POLYGLUE_STREAM_END;

}  // namespace polyglue::abi
#endif

#endif
