#ifndef ARITHMETIC_PROVIDERS_H
#define ARITHMETIC_PROVIDERS_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

// Binds a probe written in C in the process runtime and sets it as the probe service, as a native core does at startup. Shared by the Dart and WASM fixtures.
polyglue_status arithmetic_providers_set_service(void);

// Calls the current probe service through the C ABI and checks every value conversion.
polyglue_status arithmetic_providers_verify_service(void);

// Calls reset on the current probe service, for a check that calls it from a thread the host did not start.
polyglue_status arithmetic_providers_reset_service(void);

#ifdef __cplusplus
}
#endif

#endif
