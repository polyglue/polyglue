#ifndef POLYGLUE_LIST_FIXTURE_H
#define POLYGLUE_LIST_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status bind_c_list_store(pg_token context, pg_token* owner);
void complete_c_list_call(void);
void check_c_list_consumer(pg_token owner);
void check_c_list_capture(pg_token context, pg_token owner);
void check_c_scalar_lists(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
