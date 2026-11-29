#pragma once

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status bind_cpp_configuration(pg_token context, pg_token* owner);
pg_status verify_foreign_configuration(pg_token owner);

#ifdef __cplusplus
}
#endif
