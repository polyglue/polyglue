#ifndef POLYGLUE_ARRAY_PROVIDER_H
#define POLYGLUE_ARRAY_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_fixture_array_bind_cpp(polyglue_token context, polyglue_token* owner);
int polyglue_fixture_array_check_cpp(polyglue_token owner);

/* Sets a C++ store as the store service. */
polyglue_status polyglue_fixture_array_set_service(void);

/* Calls the current store service from C++ and returns 1 when every check passes. */
int polyglue_fixture_array_check_service(void);

#ifdef __cplusplus
}
#endif

#endif
