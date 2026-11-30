#include "polyglue-native.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition);      \
            abort();                                                                     \
        }                                                                                \
    } while (0)

static uint64_t double_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static uint32_t float_bits(float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static int text_equals(pg_bytes_view view, const char *expected) {
    return view.size == strlen(expected) && (view.size == 0 || memcmp(view.data, expected, view.size) == 0);
}

/* Integer, enum and flags constants are constant expressions, so they size arrays and label cases. */
_Static_assert(PG_LIMITS_MAX_ITEMS == 128 && PG_LIMITS_ALIAS == PG_LIMITS_MAX_ITEMS, "constant expressions");

int main(void) {
    uint8_t buffer[PG_LIMITS_MAX_ITEMS] = {0};

    switch (PG_LIMITS_DEFAULT_LEVEL) {
        case PG_LIMITS_ENUM_LEVEL_HIGH:
            break;
        default:
            CHECK(0);
    }

    CHECK(sizeof buffer == 128 && buffer[127] == 0);
    CHECK(PG_LIMITS_SMALLEST == INT64_MIN && PG_LIMITS_LARGEST == UINT64_MAX && PG_LIMITS_TINY == INT8_MIN);
    CHECK(PG_LIMITS_ENABLED == 1 && PG_LIMITS_WRITE_ACCESS == PG_LIMITS_FLAGS_ACCESS_WRITE);
    CHECK(double_bits(PG_LIMITS_RATIO) == UINT64_C(0x3fb999999999999a));
    CHECK(float_bits(PG_LIMITS_NEGATIVE_ZERO) == UINT32_C(0x80000000));
    CHECK(text_equals(PG_LIMITS_NAME, "Ol\xc3\xa1 \"PolyGlue\" \?\?=") && text_equals(PG_LIMITS_EMPTY, ""));

    CHECK(PG_LIMITS_PRIMES.count == 4 && PG_LIMITS_PRIMES.data[3] == 7);
    CHECK(PG_LIMITS_NOTHING.count == 0 && PG_LIMITS_NOTHING.data == NULL);
    CHECK(PG_LIMITS_WEIGHTS.count == 3 && double_bits(PG_LIMITS_WEIGHTS.data[1]) == UINT64_C(0x8000000000000000) && PG_LIMITS_WEIGHTS.data[2] == 1e308);
    CHECK(PG_LIMITS_LABELS.count == 3 && text_equals(PG_LIMITS_LABELS.elements[1], "") && text_equals(PG_LIMITS_LABELS.elements[2], "\xc3\xa7"));
    CHECK(PG_LIMITS_LEVELS.count == 2 && PG_LIMITS_LEVELS.data[0] == PG_LIMITS_ENUM_LEVEL_LOW);
    puts("C constants passed");
    return 0;
}
