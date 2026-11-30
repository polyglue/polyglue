#ifndef POLYGLUE_SWIFT_VALUE_LIST_PROVIDER_H
#define POLYGLUE_SWIFT_VALUE_LIST_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status polyglue_fixture_bind_value_list_store(polyglue_token context, polyglue_token* owner);
int polyglue_fixture_check_value_list_store(polyglue_token context, polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
