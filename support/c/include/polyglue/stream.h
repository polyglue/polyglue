#ifndef POLYGLUE_STREAM_H
#define POLYGLUE_STREAM_H

#include <polyglue/async.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_STREAM_DEFAULT_CAPACITY 16u
#define PG_STREAM_MAX_CAPACITY 65536u
#define PG_STREAM_ITEM 1u
#define PG_STREAM_END 2u

typedef struct pg_stream_event {
    uint32_t kind;
    pg_status status;
    pg_async_payload item;
} pg_stream_event;

PG_API pg_status PG_CALL pg_stream_create(pg_token scope, uint32_t capacity, pg_token* producer, pg_token* source);
PG_API pg_status PG_CALL pg_stream_subscribe(pg_token source, pg_token* subscription);
PG_API pg_status PG_CALL pg_stream_request(pg_token subscription, uint64_t count);
PG_API pg_status PG_CALL pg_stream_watch(pg_token subscription, pg_notification* notification);
PG_API pg_status PG_CALL pg_stream_take(pg_token subscription, pg_stream_event* event);
PG_API pg_status PG_CALL pg_stream_cancel(pg_token subscription);
PG_API pg_status PG_CALL pg_stream_offer(pg_token producer, pg_async_payload* item);
PG_API pg_status PG_CALL pg_stream_producer_watch(pg_token producer, pg_notification* notification);
PG_API pg_status PG_CALL pg_stream_end(pg_token producer, pg_status status);
PG_API pg_status PG_CALL pg_stream_release(pg_token ticket);

/* A stream source returned by a call moves to the caller, because a source ticket cannot be retained. */
static inline pg_status pg_stream_adopt(pg_token source, pg_token* owner) {
    *owner = source;
    return PG_OK;
}

static inline void pg_stream_clear(pg_token* ticket) {
    if (!pg_provider_is_empty(*ticket)) {
        const pg_token empty = {{0, 0}, 0, 0};
        (void)pg_stream_release(*ticket);
        *ticket = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
