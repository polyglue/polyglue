#ifndef POLYGLUE_NOMINAL_CHOICES_FIXTURE_H
#define POLYGLUE_NOMINAL_CHOICES_FIXTURE_H

#include "polyglue-native.h"

#ifdef __cplusplus
extern "C" {
#endif

pg_status bind_c_choices(pg_token context, pg_token* owner);
void finish_c_choices(void);
void check_c_choices(pg_token context, pg_token owner, void (*finish)(void));

#ifdef __cplusplus
}
#endif

#endif
