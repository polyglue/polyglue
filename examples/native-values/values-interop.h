#ifndef POLYGLUE_VALUES_INTEROP_H
#define POLYGLUE_VALUES_INTEROP_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_cpp_value_store(polyglue_token context, polyglue_token* owner);

/* Sets a C++ store as the store service. */
polyglue_status set_cpp_value_store_service(void);

/* Calls the current store service from C++. */
polyglue_status verify_value_store_service(void);

/* Gets a C ABI reference to the current store service. */
polyglue_status get_value_store_service(polyglue_token* owner);

#ifdef __cplusplus
}
#endif

#endif
