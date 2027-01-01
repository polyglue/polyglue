#include <stdint.h>

/* An app binary that was built with the first version of the Dart support. */

#if defined(_WIN32)
#define ABI_MISMATCH_EXPORT __declspec(dllexport)
#else
#define ABI_MISMATCH_EXPORT __attribute__((visibility("default")))
#endif

ABI_MISMATCH_EXPORT uint32_t polyglue_dart_abi(void) {
    return 1;
}
