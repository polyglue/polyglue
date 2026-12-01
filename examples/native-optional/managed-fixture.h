#ifndef POLYGLUE_MANAGED_OPTIONAL_FIXTURE_H
#define POLYGLUE_MANAGED_OPTIONAL_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_optional_fixture_bind(polyglue_token context, polyglue_token* owner);
polyglue_status polyglue_optional_fixture_verify(polyglue_token owner);

/* Sets the C++ preferences as the preferences service. */
polyglue_status polyglue_optional_fixture_set_service(void);

/* Calls the current preferences service from C++. */
polyglue_status polyglue_optional_fixture_verify_service(void);

#ifdef __cplusplus
}
#endif

#endif
