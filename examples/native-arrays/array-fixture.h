#ifndef POLYGLUE_ARRAY_FIXTURE_H
#define POLYGLUE_ARRAY_FIXTURE_H

#include "polyglue-native.h"

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_fixture_array_bind(pg_token context, pg_token* owner);
int pg_fixture_array_check(pg_token context, pg_token owner);
int pg_fixture_array_check_deferred(pg_token context);

#ifdef __cplusplus
}
#endif

#endif
