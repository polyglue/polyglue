#ifndef POLYGLUE_ARRAY_FIXTURE_H
#define POLYGLUE_ARRAY_FIXTURE_H

#include "polyglue-native.h"

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_fixture_array_bind(polyglue_token context, polyglue_token* owner);
int polyglue_fixture_array_check(polyglue_token context, polyglue_token owner);
int polyglue_fixture_array_check_deferred(polyglue_token context);

#ifdef __cplusplus
}
#endif

#endif
