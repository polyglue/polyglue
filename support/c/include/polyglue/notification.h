#ifndef POLYGLUE_NOTIFICATION_H
#define POLYGLUE_NOTIFICATION_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(PG_CALL* pg_notify)(void* data);

typedef struct pg_notification {
    void* data;
    pg_notify notify;
    pg_notify destroy;
} pg_notification;

#ifdef __cplusplus
}
#endif

#endif
