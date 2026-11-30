#ifndef POLYGLUE_APPLE_AUDIO_FIXTURE_H
#define POLYGLUE_APPLE_AUDIO_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_audio_play(polyglue_token context, polyglue_token owner, const char* url);
polyglue_status polyglue_audio_pause(polyglue_token context, polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
