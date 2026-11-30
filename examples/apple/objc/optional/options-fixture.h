#ifndef POLYGLUE_OBJC_OPTIONS_FIXTURE_H
#define POLYGLUE_OBJC_OPTIONS_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_fixture_bind_options(polyglue_token context, polyglue_token *owner);
polyglue_status polyglue_fixture_verify_options(polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
