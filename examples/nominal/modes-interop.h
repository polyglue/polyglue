#pragma once

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_cpp_configuration(polyglue_token context, polyglue_token* owner);
polyglue_status verify_foreign_configuration(polyglue_token owner);

/* Sets a C++ configuration as the configuration service. */
polyglue_status set_cpp_configuration_service(void);

/* Calls the current configuration service through C++ and through the C ABI. */
polyglue_status verify_configuration_service(void);

#ifdef __cplusplus
}
#endif
