#ifndef POLYGLUE_VALUES_FIXTURE_H
#define POLYGLUE_VALUES_FIXTURE_H

#include "polyglue-native.h"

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
    int mode;
} value_fixture;

pg_status bind_c_store(pg_token context, value_fixture* fixture, pg_token* owner);
void check_c_values(pg_token owner);
void check_bytes(pg_token owner, pg_value_kind kind, pg_bytes_view expected);

#ifdef __cplusplus
}
#endif

#endif
