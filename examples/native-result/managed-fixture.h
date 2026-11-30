#ifndef POLYGLUE_MANAGED_RESULT_FIXTURE_H
#define POLYGLUE_MANAGED_RESULT_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_result_fixture_bind(polyglue_token context, polyglue_token* owner);
polyglue_status polyglue_result_fixture_verify(polyglue_token context, polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
