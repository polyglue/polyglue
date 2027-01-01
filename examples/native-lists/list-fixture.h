#ifndef LISTS_LIST_FIXTURE_H
#define LISTS_LIST_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status create_c_list_store(polyglue_token* store);

/* Finishes the call of later that the C store keeps. */
void complete_c_list_call(void);

void check_c_list_consumer(polyglue_token store);
void check_c_list_capture(polyglue_token store);
void check_c_list_results(polyglue_token store);
void check_c_scalar_lists(polyglue_token store);

#ifdef __cplusplus
}
#endif

#endif
