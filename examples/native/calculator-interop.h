#ifndef POLYGLUE_CALCULATOR_INTEROP_H
#define POLYGLUE_CALCULATOR_INTEROP_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

pg_status bind_cpp_calculator(pg_token context, pg_token* owner);
pg_status verify_foreign_calculator(pg_token owner);

#ifdef __cplusplus
}
#endif

#endif
