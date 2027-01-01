#ifndef POLYGLUE_CALCULATOR_FIXTURE_H
#define POLYGLUE_CALCULATOR_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_c_fixture(unsigned* destructions, polyglue_token* owner);
void check_c_consumer(polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
