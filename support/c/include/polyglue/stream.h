#ifndef POLYGLUE_STREAM_H
#define POLYGLUE_STREAM_H

#include <polyglue/notification.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_STREAM_DEFAULT_CAPACITY 16u
#define POLYGLUE_STREAM_MAX_CAPACITY 65536u

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_create(polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_subscribe(polyglue_token source, polyglue_token* subscription, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_request(polyglue_token subscription, uint64_t count, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_watch(polyglue_token subscription, polyglue_notification* notification, polyglue_error_details** details);
/* Writes the next item, whose memory the owner keeps, and sets present to 1, or sets it to 0 when the stream ended. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, uint8_t* present, void* item, uint64_t size, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_cancel(polyglue_token subscription, polyglue_error_details** details);
/* Offers a borrowed item, which is copied. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, const void* item, uint64_t size, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_producer_watch(polyglue_token producer, polyglue_notification* notification, polyglue_error_details** details);
/* Signals once when the reader cancels or an unread source is released, and at once when that already happened, so a producer that waits for its own source can stop. It signals before the producer watch of the same cancellation. An ended stream refuses the watch and drops an armed one without a signal. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_producer_cancel_watch(polyglue_token producer, polyglue_notification* notification, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_end(polyglue_token producer, polyglue_status status, polyglue_error_details** details);
/* Ends a stream with owned error details whose code is the failure status. The call takes the details in every case, including when it fails. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_fail(polyglue_token producer, polyglue_error_details* failure, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_release(polyglue_token ticket, polyglue_error_details** details);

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

inline constexpr auto streamDefaultCapacity = POLYGLUE_STREAM_DEFAULT_CAPACITY;
inline constexpr auto streamMaxCapacity = POLYGLUE_STREAM_MAX_CAPACITY;

}  // namespace polyglue::abi
#endif

#endif
