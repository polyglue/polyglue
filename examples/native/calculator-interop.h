#ifndef POLYGLUE_CALCULATOR_INTEROP_H
#define POLYGLUE_CALCULATOR_INTEROP_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_cpp_calculator(polyglue_token context, polyglue_token* owner);
polyglue_status verify_foreign_calculator(polyglue_token owner);

/* Sets a C++ calculator as the calculator service. */
polyglue_status set_cpp_calculator_service(void);

/* Calls the current calculator service from a new C++ thread. */
polyglue_status verify_calculator_service(void);

#ifdef __cplusplus
}
#endif

#endif
