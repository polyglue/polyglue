#ifndef POLYGLUE_CALCULATOR_FIXTURE_H
#define POLYGLUE_CALCULATOR_FIXTURE_H

#include "polyglue-native.h"

#ifdef __cplusplus
extern "C" {
#endif

pg_status bind_c_fixture(pg_token context, unsigned* destructions, pg_token* owner);
void check_c_consumer(pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
