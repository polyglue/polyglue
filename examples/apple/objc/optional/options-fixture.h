#ifndef POLYGLUE_OBJC_OPTIONS_FIXTURE_H
#define POLYGLUE_OBJC_OPTIONS_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets a C++ options store as the options store service. */
polyglue_status polyglue_fixture_set_options(void);

/* Calls the current options store service from C++. */
polyglue_status polyglue_fixture_verify_options(void);

#ifdef __cplusplus
}
#endif

#endif
