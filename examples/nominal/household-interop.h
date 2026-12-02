#pragma once

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets a C++ configuration as the configuration service. */
polyglue_status set_cpp_configuration_service(void);

/* Calls the current configuration service through C++ and through the C ABI. */
polyglue_status verify_configuration_service(void);

/* Gets a C ABI reference to the current configuration service. */
polyglue_status get_configuration_service(polyglue_token* owner);

#ifdef __cplusplus
}
#endif
