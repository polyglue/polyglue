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

static int bytes_equal(polyglue_bytes_view view, const uint8_t *expected, uint64_t size) {
    return view.size == size && (size == 0 || memcmp(view.data, expected, (size_t)size) == 0);
}

int main(void) {
    static const uint8_t signature[] = {80, 0, 255};
    static const uint8_t header[] = {0, 255};
    static const uint8_t greeting[] = {'o', 'l', 0xc3, 0xa1};

    CHECK(bytes_equal(POLYGLUE_SETTINGS_SIGNATURE, signature, 3) && POLYGLUE_SETTINGS_BLANK.size == 0);
    CHECK(!POLYGLUE_SETTINGS_MISSING.present && POLYGLUE_SETTINGS_RETRIES.present && POLYGLUE_SETTINGS_RETRIES.value == 3);
    CHECK(POLYGLUE_SETTINGS_FLOOR.value == INT64_MIN && POLYGLUE_SETTINGS_CEILING.value == UINT64_MAX);
    CHECK(POLYGLUE_SETTINGS_OFFSET.present && double_bits(POLYGLUE_SETTINGS_OFFSET.value) == UINT64_C(0x8000000000000000));
    CHECK(POLYGLUE_SETTINGS_GREETING.present && bytes_equal(POLYGLUE_SETTINGS_GREETING.value, greeting, 4) && !POLYGLUE_SETTINGS_SILENCE.present);
    CHECK(POLYGLUE_SETTINGS_HEADER.present && bytes_equal(POLYGLUE_SETTINGS_HEADER.value, header, 2));
    puts("C optional and bytes constants passed");
    return 0;
}
