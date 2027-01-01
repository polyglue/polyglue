#include <settings/constants.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static uint64_t double_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static int bytes_equal(polyglue_bytes_view view, const uint8_t* expected, uint64_t size) {
    return view.size == size && (size == 0 || memcmp(view.data, expected, (size_t)size) == 0);
}

int main(void) {
    static const uint8_t signature[] = {80, 0, 255};
    static const uint8_t header[] = {0, 255};
    static const uint8_t greeting[] = {'o', 'l', 0xc3, 0xa1};

    CHECK(bytes_equal(SETTINGS_SIGNATURE, signature, 3) && SETTINGS_BLANK.size == 0);
    CHECK(SETTINGS_MISSING == NULL && SETTINGS_RETRIES != NULL && *SETTINGS_RETRIES == 3);
    CHECK(*SETTINGS_FLOOR == INT64_MIN && *SETTINGS_CEILING == UINT64_MAX);
    CHECK(double_bits(*SETTINGS_OFFSET) == UINT64_C(0x8000000000000000));
    CHECK(bytes_equal(*SETTINGS_GREETING, greeting, 4) && SETTINGS_SILENCE == NULL);
    CHECK(bytes_equal(*SETTINGS_HEADER, header, 2));
    puts("C optional and bytes constants passed");
    return 0;
}
