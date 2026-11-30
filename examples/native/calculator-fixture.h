#ifndef POLYGLUE_CALCULATOR_FIXTURE_H
#define POLYGLUE_CALCULATOR_FIXTURE_H

#include "polyglue-native.h"

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_c_fixture(polyglue_token context, unsigned* destructions, polyglue_token* owner);
void check_c_consumer(polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
