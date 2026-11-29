#ifndef POLYGLUE_SWIFT_RESULT_FIXTURE_H
#define POLYGLUE_SWIFT_RESULT_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_swift_result_bind(pg_token context, pg_token* owner);
pg_status pg_swift_result_verify(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
