#ifndef POLYGLUE_SWIFT_VALUE_LIST_PROVIDER_H
#define POLYGLUE_SWIFT_VALUE_LIST_PROVIDER_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status pg_fixture_bind_value_list_store(pg_token context, pg_token* owner);
int pg_fixture_check_value_list_store(pg_token context, pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
