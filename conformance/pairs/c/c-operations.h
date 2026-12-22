#ifndef CONFORMANCE_PAIRS_C_OPERATIONS_H
#define CONFORMANCE_PAIRS_C_OPERATIONS_H

#include "pairs.h"

/* Defines the next and echo operations of a type with a table. */
#define C_SCALAR_OPERATIONS(name, type)                                                                                          \
    static polyglue_status POLYGLUE_CALL next_##name(void* cookie, type value, type* result, polyglue_error_details** details) { \
        (void)cookie;                                                                                                            \
        (void)details;                                                                                                           \
        return c_##name##_follow(value, result) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;                                        \
    }                                                                                                                            \
                                                                                                                                 \
    static polyglue_status POLYGLUE_CALL echo_##name(void* cookie, type value, type* result, polyglue_error_details** details) { \
        (void)cookie;                                                                                                            \
        (void)details;                                                                                                           \
        *result = value;                                                                                                         \
        return POLYGLUE_OK;                                                                                                      \
    }

#endif
