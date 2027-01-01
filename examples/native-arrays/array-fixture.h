#ifndef ARRAY_FIXTURE_H
#define ARRAY_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status array_fixture_create(polyglue_token* self);
int array_fixture_check(polyglue_token store);
int array_fixture_check_deferred(void);

#ifdef __cplusplus
}
#endif

#endif
