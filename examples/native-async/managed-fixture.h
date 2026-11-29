#ifndef POLYGLUE_MANAGED_ASYNC_FIXTURE_H
#define POLYGLUE_MANAGED_ASYNC_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_async_fixture_bind_sensor(pg_token context, pg_token* owner);
pg_status pg_async_fixture_bind_messages(pg_token context, pg_token* owner);
uint8_t pg_async_fixture_echo_pending(void);
pg_status pg_async_fixture_finish_echo(void);

#ifdef __cplusplus
}
#endif

#endif
