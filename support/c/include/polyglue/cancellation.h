#ifndef POLYGLUE_CANCELLATION_H
#define POLYGLUE_CANCELLATION_H

#include <polyglue/abi.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_source_create(polyglue_token context, polyglue_token* source);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_source_token(polyglue_token source, polyglue_token* token);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_source_request(polyglue_token source);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_source_release(polyglue_token source);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_token_retain(polyglue_token token, polyglue_token* retained);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_token_requested(polyglue_token token, uint8_t* requested);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_token_subscribe(polyglue_token token, polyglue_notification* notification, polyglue_token* observer);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_token_release(polyglue_token token);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_cancel_observer_release(polyglue_token observer);

#ifdef __cplusplus
}
#endif

#endif
