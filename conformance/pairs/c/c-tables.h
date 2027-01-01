#ifndef CONFORMANCE_PAIRS_C_TABLES_H
#define CONFORMANCE_PAIRS_C_TABLES_H

#include <float.h>
#include <math.h>
#include <polyglue/value.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define C_COUNT(table) (sizeof(table) / sizeof((table)[0]))

/* Two numbers are the same when their bits are equal. Every NaN is the same value. */
#define C_SAME_NUMBER(left, right) (((left) != (left) && (right) != (right)) || memcmp(&(left), &(right), sizeof(left)) == 0)
#define C_SAME_BYTES(left, right) (memcmp(&(left), &(right), sizeof(left)) == 0)

/* Defines the function that returns the value after a known one of a table. The first match counts, because the minimum of an unsigned type is zero. */
#define C_FOLLOW(name, type, same)                                           \
    static inline int name##_follow(type value, type* next) {                \
        for (size_t index = 0; index < C_COUNT(name##_values); ++index) {    \
            if (same(name##_values[index], value)) {                         \
                *next = name##_values[(index + 1) % C_COUNT(name##_values)]; \
                return 1;                                                    \
            }                                                                \
        }                                                                    \
                                                                             \
        return 0;                                                            \
    }

#define C_SCALAR_TABLE(name, type, names, ...)         \
    static const char* const name##_names[] = names;   \
    static const type name##_values[] = {__VA_ARGS__}; \
    C_FOLLOW(name, type, C_SAME_NUMBER)

#define C_BOOL_NAMES {"scalars.bool.false", "scalars.bool.true"}
#define C_INTEGER_NAMES(type) {"scalars." type ".minimum", "scalars." type ".maximum", "scalars." type ".zero"}
#define C_FLOAT_NAMES(type) {"scalars." type ".negative-zero", "scalars." type ".nan", "scalars." type ".infinity", "scalars." type ".subnormal", "scalars." type ".maximum"}

C_SCALAR_TABLE(c_bool, uint8_t, C_BOOL_NAMES, 0, 1)
C_SCALAR_TABLE(c_int8, int8_t, C_INTEGER_NAMES("int8"), INT8_MIN, INT8_MAX, 0)
C_SCALAR_TABLE(c_int16, int16_t, C_INTEGER_NAMES("int16"), INT16_MIN, INT16_MAX, 0)
C_SCALAR_TABLE(c_int32, int32_t, C_INTEGER_NAMES("int32"), INT32_MIN, INT32_MAX, 0)
C_SCALAR_TABLE(c_int64, int64_t, C_INTEGER_NAMES("int64"), INT64_MIN, INT64_MAX, 0)
C_SCALAR_TABLE(c_uint8, uint8_t, C_INTEGER_NAMES("uint8"), 0, UINT8_MAX, 0)
C_SCALAR_TABLE(c_uint16, uint16_t, C_INTEGER_NAMES("uint16"), 0, UINT16_MAX, 0)
C_SCALAR_TABLE(c_uint32, uint32_t, C_INTEGER_NAMES("uint32"), 0, UINT32_MAX, 0)
C_SCALAR_TABLE(c_uint64, uint64_t, C_INTEGER_NAMES("uint64"), 0, UINT64_MAX, 0)
C_SCALAR_TABLE(c_float32, float, C_FLOAT_NAMES("float32"), -0.0f, NAN, INFINITY, FLT_TRUE_MIN, FLT_MAX)
C_SCALAR_TABLE(c_float64, double, C_FLOAT_NAMES("float64"), -0.0, (double)NAN, (double)INFINITY, DBL_TRUE_MIN, DBL_MAX)

#define C_LARGE_SIZE ((size_t)1048576)

/* Fills size bytes with the pattern every host computes for the large case. */
static inline void c_fill_large(uint8_t* bytes) {
    for (size_t index = 0; index < C_LARGE_SIZE; ++index) {
        bytes[index] = (uint8_t)(index * 31 % 251);
    }
}

static inline int c_view_is(polyglue_bytes_view left, polyglue_bytes_view right) {
    return left.size == right.size && (left.size == 0 || memcmp(left.data, right.data, (size_t)left.size) == 0);
}

/* The accent of the word is a separate code point, so a host that normalizes text fails. */
static const uint8_t c_unicode[] = "Ac\xCC\xA7\x61\xCC\x83o \xE6\x9D\xB1\xE4\xBA\xAC \xF0\x9F\x8E\x89";
static const uint8_t c_embedded_text[] = {'a', 0, 'b'};
static const uint8_t c_malformed_text[] = {'a', 0xFF, 'b'};
static const uint8_t c_embedded_bytes[] = {0, 1, 0, 255};

static const char* const c_text_names[] = {"strings.string.empty", "strings.string.unicode", "strings.string.embedded-nul"};
static const polyglue_bytes_view c_text_values[] = {{NULL, 0}, {c_unicode, sizeof(c_unicode) - 1}, {c_embedded_text, sizeof(c_embedded_text)}};
static const char* const c_bytes_names[] = {"strings.bytes.empty", "strings.bytes.embedded-nul", "strings.bytes.large"};

#endif
