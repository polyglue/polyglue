#ifndef POLYGLUE_MANAGED_ASYNC_FIXTURE_H
#define POLYGLUE_MANAGED_ASYNC_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_async_fixture_bind_sensor(polyglue_token context, polyglue_token* owner);
polyglue_status polyglue_async_fixture_bind_messages(polyglue_token context, polyglue_token* owner);

/* Set the C++ sensor and messages as their services. */
polyglue_status polyglue_async_fixture_set_sensor(void);
polyglue_status polyglue_async_fixture_set_messages(void);

uint8_t polyglue_async_fixture_echo_pending(void);
polyglue_status polyglue_async_fixture_finish_echo(void);

#ifdef __cplusplus
}
#endif

#endif
