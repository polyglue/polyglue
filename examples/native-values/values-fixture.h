#ifndef POLYGLUE_VALUES_FIXTURE_H
#define POLYGLUE_VALUES_FIXTURE_H

#include "messages.h"

#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); abort(); } } while (0)

#ifdef __cplusplus
extern "C" {
#endif

typedef struct value_fixture {
    unsigned calls;
    unsigned destructions;
    uint8_t* original;
    int availability;
} value_fixture;

polyglue_status bind_c_store(polyglue_token context, value_fixture* fixture, polyglue_token* owner);
void check_c_values(polyglue_token owner);
void check_bytes(polyglue_token owner, polyglue_value_kind kind, polyglue_bytes_view expected);

#ifdef __cplusplus
}
#endif

#endif
