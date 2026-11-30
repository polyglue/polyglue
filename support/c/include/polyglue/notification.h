#ifndef POLYGLUE_NOTIFICATION_H
#define POLYGLUE_NOTIFICATION_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(POLYGLUE_CALL* polyglue_notify)(void* data);

typedef struct polyglue_notification {
    void* data;
    polyglue_notify notify;
    polyglue_notify destroy;
} polyglue_notification;

#ifdef __cplusplus
}
#endif

#endif
