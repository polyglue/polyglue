#include <quotas/constants.h>
#include <quotas/level.h>
#include <quotas/sharing.h>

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

static int text_equals(polyglue_bytes_view view, const char *expected) {
    return view.size == strlen(expected) && (view.size == 0 || memcmp(view.data, expected, view.size) == 0);
}

/* Integer, enum and flags constants are constant expressions, so they size arrays and label cases. */
_Static_assert(QUOTAS_MAX_ITEMS == 128 && QUOTAS_ALIAS == QUOTAS_MAX_ITEMS, "constant expressions");

int main(void) {
    uint8_t buffer[QUOTAS_MAX_ITEMS] = {0};

    switch (QUOTAS_DEFAULT_LEVEL) {
        case QUOTAS_LEVEL_HIGH:
            break;
        default:
            CHECK(0);
    }

    CHECK(sizeof buffer == 128 && buffer[127] == 0);
    CHECK(QUOTAS_SMALLEST == INT64_MIN && QUOTAS_LARGEST == UINT64_MAX && QUOTAS_TINY == INT8_MIN);
    CHECK(QUOTAS_ENABLED == 1 && QUOTAS_WRITE_SHARING == QUOTAS_SHARING_WRITE);
    CHECK(double_bits(QUOTAS_RATIO) == UINT64_C(0x3fb999999999999a));
    CHECK(float_bits(QUOTAS_NEGATIVE_ZERO) == UINT32_C(0x80000000));
    CHECK(text_equals(QUOTAS_NAME, "Ol\xc3\xa1 \"PolyGlue\" \?\?=") && text_equals(QUOTAS_EMPTY, ""));

    const int32_t *primes = QUOTAS_PRIMES.items;
    const double *weights = QUOTAS_WEIGHTS.items;
    const polyglue_bytes_view *labels = QUOTAS_LABELS.items;
    const quotas_level *levels = QUOTAS_LEVELS.items;
    CHECK(QUOTAS_PRIMES.count == 4 && primes[3] == 7);
    CHECK(QUOTAS_NOTHING.count == 0 && QUOTAS_NOTHING.items == NULL);
    CHECK(QUOTAS_WEIGHTS.count == 3 && double_bits(weights[1]) == UINT64_C(0x8000000000000000) && double_bits(weights[2]) == UINT64_C(0x7fe1ccf385ebc8a0));
    CHECK(QUOTAS_LABELS.count == 3 && text_equals(labels[1], "") && text_equals(labels[2], "\xc3\xa7"));
    CHECK(QUOTAS_LEVELS.count == 2 && levels[0] == QUOTAS_LEVEL_LOW);
    puts("C constants passed");
    return 0;
}
