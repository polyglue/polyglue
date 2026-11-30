#ifndef PLAYER_CORE_H
#define PLAYER_CORE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The app calls this once at startup. The C++ core sets its silent player as the media player service. */
polyglue_status player_core_start(void);

/* The C++ core plays a URL on whichever media player is the current service. */
polyglue_status player_core_play(const char* url);

/* The C++ core reads the position of the current media player, in seconds. */
polyglue_status player_core_position(double* position);

#ifdef __cplusplus
}
#endif

#endif
