#ifndef SERVICES_HOST_H
#define SERVICES_HOST_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens the shared context, selects it as the default and registers the C++ translator. */
polyglue_status services_start(void);

/* Gets the media player another layer registered, then plays and pauses the URL from C++. */
polyglue_status services_play_media(const char* url);

/* Removes the C++ registrations and closes the context. */
polyglue_status services_stop(void);

#ifdef __cplusplus
}
#endif

#endif
