#ifndef POLYGLUE_MANAGED_OPTIONAL_FIXTURE_H
#define POLYGLUE_MANAGED_OPTIONAL_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_optional_fixture_bind(pg_token context, pg_token* owner);
pg_status pg_optional_fixture_verify(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
