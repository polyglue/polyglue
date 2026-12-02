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

/* The C++ core reads the name of the device service and reports whether it is the expected one. The first read creates the implementation the IDL names. */
polyglue_status player_core_device_name_is(const char* expected);

/* The C++ core starts the recorder service and reports its failure when the message explains it. */
polyglue_status player_core_recorder_failure(const char* explanation);

#ifdef __cplusplus
}
#endif

#endif
