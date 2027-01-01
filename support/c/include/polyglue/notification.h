#ifndef POLYGLUE_NOTIFICATION_H
#define POLYGLUE_NOTIFICATION_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(POLYGLUE_CALL* polyglue_notify)(void* data);

/* A call the runtime makes once. The destroy function is NULL when the data needs none. */
typedef struct polyglue_notification {
    void* data;
    polyglue_notify notify;
    polyglue_notify destroy;
} polyglue_notification;

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Notification = polyglue_notification;
using Notify = polyglue_notify;

}  // namespace polyglue::abi
#endif

#endif
