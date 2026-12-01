#ifndef POLYGLUE_MANAGED_RESULT_FIXTURE_H
#define POLYGLUE_MANAGED_RESULT_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets the C++ login service as the login service. */
polyglue_status polyglue_result_fixture_set_service(void);

/* Calls the current login service from C++. */
polyglue_status polyglue_result_fixture_verify_service(void);

#ifdef __cplusplus
}
#endif

#endif
