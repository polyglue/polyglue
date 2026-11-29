#ifndef POLYGLUE_OBJC_OPTIONS_FIXTURE_H
#define POLYGLUE_OBJC_OPTIONS_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_fixture_bind_options(pg_token context, pg_token *owner);
pg_status pg_fixture_verify_options(pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
