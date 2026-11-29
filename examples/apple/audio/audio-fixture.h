#ifndef POLYGLUE_APPLE_AUDIO_FIXTURE_H
#define POLYGLUE_APPLE_AUDIO_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_audio_play(pg_token context, pg_token owner, const char* url);
pg_status pg_audio_pause(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
