#ifndef POLYGLUE_CANCELLATION_H
#define POLYGLUE_CANCELLATION_H

#include <polyglue/abi.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

PG_API pg_status PG_CALL pg_cancel_source_create(pg_token context, pg_token* source);
PG_API pg_status PG_CALL pg_cancel_source_token(pg_token source, pg_token* token);
PG_API pg_status PG_CALL pg_cancel_source_request(pg_token source);
PG_API pg_status PG_CALL pg_cancel_source_release(pg_token source);

PG_API pg_status PG_CALL pg_cancel_token_retain(pg_token token, pg_token* retained);
PG_API pg_status PG_CALL pg_cancel_token_requested(pg_token token, uint8_t* requested);
PG_API pg_status PG_CALL pg_cancel_token_subscribe(pg_token token, pg_notification* notification, pg_token* observer);
PG_API pg_status PG_CALL pg_cancel_token_release(pg_token token);

PG_API pg_status PG_CALL pg_cancel_observer_release(pg_token observer);

#ifdef __cplusplus
}
#endif

#endif
