#ifndef POLYGLUE_VALUES_FIXTURE_H
#define POLYGLUE_VALUES_FIXTURE_H

#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(condition)                                                  \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            abort();                                                        \
        }                                                                   \
    } while (0)

#ifdef __cplusplus
extern "C" {
#endif

typedef struct value_fixture {
    unsigned calls;
    unsigned destructions;
    uint8_t* original;
    int availability;
} value_fixture;

/* Makes a store in C that counts its calls in the fixture. */
polyglue_status bind_c_store(value_fixture* fixture, polyglue_token* store);

/* Calls a store of any language from C. */
void check_c_values(polyglue_token store);
void check_bytes(polyglue_bytes_view value, polyglue_bytes_view expected);

#ifdef __cplusplus
}
#endif

#endif
