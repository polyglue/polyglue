#ifndef CONFORMANCE_PAIRS_C_OPERATIONS_H
#define CONFORMANCE_PAIRS_C_OPERATIONS_H

#include <polyglue/value.h>

/* Every operation of a case table refuses an input that is not one of its cases. */
static inline polyglue_status c_refuse(polyglue_error_details** details) {
    return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("C received a value that is not a case"), details);
}

/* Defines the next and echo operations of a type with a table. */
#define C_SCALAR_OPERATIONS(name, type)                                                                                     \
    static polyglue_status next_##name(void* cookie, type value, polyglue_reply* reply, polyglue_error_details** details) { \
        (void)cookie;                                                                                                       \
        type next = value;                                                                                                  \
        return c_##name##_follow(value, &next) ? polyglue_submit(reply, &next, sizeof(next), details) : c_refuse(details);  \
    }                                                                                                                       \
                                                                                                                            \
    static polyglue_status echo_##name(void* cookie, type value, polyglue_reply* reply, polyglue_error_details** details) { \
        (void)cookie;                                                                                                       \
        return polyglue_submit(reply, &value, sizeof(value), details);                                                      \
    }

#endif
