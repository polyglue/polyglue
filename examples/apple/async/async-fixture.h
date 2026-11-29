#ifndef POLYGLUE_SWIFT_ASYNC_FIXTURE_H
#define POLYGLUE_SWIFT_ASYNC_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_swift_bind_sensor(pg_token context, pg_token* owner);
pg_status pg_swift_bind_messages(pg_token context, pg_token* owner);
uint8_t pg_swift_echo_pending(void);
pg_status pg_swift_finish_echo(void);

#ifdef __cplusplus
}
#endif

#endif
