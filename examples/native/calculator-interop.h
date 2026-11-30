#ifndef POLYGLUE_CALCULATOR_INTEROP_H
#define POLYGLUE_CALCULATOR_INTEROP_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_cpp_calculator(polyglue_token context, polyglue_token* owner);
polyglue_status verify_foreign_calculator(polyglue_token owner);

#ifdef __cplusplus
}
#endif

#endif
