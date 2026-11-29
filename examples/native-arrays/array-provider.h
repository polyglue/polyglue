#ifndef POLYGLUE_ARRAY_PROVIDER_H
#define POLYGLUE_ARRAY_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_fixture_array_bind_cpp(pg_token context, pg_token* owner);
int pg_fixture_array_check_cpp(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
