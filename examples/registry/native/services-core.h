#ifndef SERVICES_CORE_H
#define SERVICES_CORE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The app calls this once at startup, like any other C++ core initialization. It sets the C++ translator service. */
polyglue_status services_start(void);

/* Gets the media player another layer set, then plays and pauses the URL from C++. */
polyglue_status services_play_media(const char* url);

#ifdef __cplusplus
}
#endif

#endif
