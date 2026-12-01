#include <stddef.h>
#include <stdint.h>

/* A library that reports a PolyGlue Dart ABI the bridge does not support. The build sets the reported ABI version and token size. */

#if defined(_WIN32)
#define ABI_MISMATCH_EXPORT __declspec(dllexport)
#else
#define ABI_MISMATCH_EXPORT __attribute__((visibility("default")))
#endif

ABI_MISMATCH_EXPORT uint32_t polyglue_dart_abi(void) {
    return REPORTED_ABI;
}

ABI_MISMATCH_EXPORT uint32_t polyglue_dart_check_contract_arithmetic(uint64_t first, uint64_t second, uint64_t third, uint64_t fourth) {
    (void)first;
    (void)second;
    (void)third;
    (void)fourth;
    return 0;
}

ABI_MISMATCH_EXPORT size_t polyglue_dart_token_size(void) {
    return REPORTED_TOKEN_SIZE;
}
