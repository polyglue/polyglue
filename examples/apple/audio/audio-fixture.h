#ifndef POLYGLUE_APPLE_AUDIO_FIXTURE_H
#define POLYGLUE_APPLE_AUDIO_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Call the current audio player service from C++. */
polyglue_status polyglue_audio_play(const char* url);
polyglue_status polyglue_audio_pause(void);

#ifdef __cplusplus
}
#endif

#endif
