#ifndef POLYGLUE_LIST_FIXTURE_H
#define POLYGLUE_LIST_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_c_list_store(polyglue_token context, polyglue_token* owner);
void complete_c_list_call(void);
void check_c_list_consumer(polyglue_token owner);
void check_c_list_capture(polyglue_token context, polyglue_token owner);
void check_c_scalar_lists(polyglue_token context, polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
