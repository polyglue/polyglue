#pragma once

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status bind_cpp_configuration(polyglue_token context, polyglue_token* owner);
polyglue_status verify_foreign_configuration(polyglue_token owner);

#ifdef __cplusplus
}
#endif
