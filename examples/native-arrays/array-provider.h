#ifndef ARRAY_PROVIDER_H
#define ARRAY_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets a C++ store as the store service. */
polyglue_status array_provider_set_service(void);

/* Calls the current store service from C++ and returns 1 when every check passes. */
int array_provider_check_service(void);

#ifdef __cplusplus
}
#endif

#endif
