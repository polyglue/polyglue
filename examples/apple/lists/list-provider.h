#ifndef POLYGLUE_SWIFT_LIST_PROVIDER_H
#define POLYGLUE_SWIFT_LIST_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets a C++ store as the store service. */
polyglue_status polyglue_fixture_set_list_store(void);

/* Calls the current store service from C++ and returns 1 when every check passes. */
int polyglue_fixture_check_list_store(void);

#ifdef __cplusplus
}
#endif

#endif
