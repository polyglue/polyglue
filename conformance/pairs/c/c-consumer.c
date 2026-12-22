#include <stdio.h>
#include <stdlib.h>

#include "c-host.h"
#include "c-tables.h"

typedef struct c_run {
    polyglue_token partner;
    const char* provider;
    char* message;
    size_t size;
} c_run;

static polyglue_status fail(const c_run* run, const char* name, const char* usage, polyglue_status status) {
    snprintf(run->message, run->size, "%s %s c->%s ended with %s", name, usage, run->provider, polyglue_status_name(status));
    return status == POLYGLUE_OK ? POLYGLUE_PROVIDER_FAILED : status;
}

static polyglue_status passed(const c_run* run, const char* name, const char* usage) {
    return pairs_roster_passed(polyglue_error_text(name), polyglue_error_text(usage), polyglue_error_text("c"), polyglue_error_text(run->provider), NULL);
}

#define C_SCALAR_CHECK(name, function, type)                                                              \
    static polyglue_status verify_##name(const c_run* run) {                                              \
        for (size_t index = 0; index < C_COUNT(c_##name##_values); ++index) {                             \
            const type value = c_##name##_values[index];                                                  \
            type expected = 0;                                                                            \
            type answer = 0;                                                                              \
            c_##name##_follow(value, &expected);                                                          \
            polyglue_status status = pairs_partner_next_##function(run->partner, value, &answer, NULL);   \
                                                                                                          \
            if (status != POLYGLUE_OK || !C_SAME(answer, expected)) {                                     \
                return fail(run, c_##name##_names[index], "input-output", status);                        \
            }                                                                                             \
                                                                                                          \
            status = pairs_partner_echo_##function(run->partner, value, &answer, NULL);                   \
                                                                                                          \
            if (status != POLYGLUE_OK || !C_SAME(answer, value)) {                                        \
                return fail(run, c_##name##_names[index], "round-trip", status);                          \
            }                                                                                             \
                                                                                                          \
            status = passed(run, c_##name##_names[index], "input-output");                                \
            status = status == POLYGLUE_OK ? passed(run, c_##name##_names[index], "round-trip") : status; \
                                                                                                          \
            if (status != POLYGLUE_OK) {                                                                  \
                return fail(run, c_##name##_names[index], "record", status);                              \
            }                                                                                             \
        }                                                                                                 \
                                                                                                          \
        return POLYGLUE_OK;                                                                               \
    }

C_SCALAR_CHECK(bool, bool, uint8_t)
C_SCALAR_CHECK(int8, int_8, int8_t)
C_SCALAR_CHECK(int16, int_16, int16_t)
C_SCALAR_CHECK(int32, int_32, int32_t)
C_SCALAR_CHECK(int64, int_64, int64_t)
C_SCALAR_CHECK(uint8, uint_8, uint8_t)
C_SCALAR_CHECK(uint16, uint_16, uint16_t)
C_SCALAR_CHECK(uint32, uint_32, uint32_t)
C_SCALAR_CHECK(uint64, uint_64, uint64_t)
C_SCALAR_CHECK(float32, float_32, float)
C_SCALAR_CHECK(float64, float_64, double)

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
    return c_view_is(view, *(const polyglue_bytes_view*)cookie) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

typedef polyglue_status (*c_view_operation)(polyglue_token owner, polyglue_bytes_view value, polyglue_token* result, polyglue_error_details** details);

static polyglue_status verify_view(const c_run* run, const char* name, const char* usage, polyglue_value_kind kind, c_view_operation operation, polyglue_bytes_view value, polyglue_bytes_view expected) {
    polyglue_token answer = POLYGLUE_TOKEN_INIT;
    polyglue_status status = operation(run->partner, value, &answer, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_value_read(answer, kind, compare, &expected, NULL);
        polyglue_value_clear(&answer);
    }

    if (status != POLYGLUE_OK) {
        return fail(run, name, usage, status);
    }

    return passed(run, name, usage);
}

static polyglue_status verify_views(const c_run* run, const char* const* names, const polyglue_bytes_view* values, size_t count, polyglue_value_kind kind, c_view_operation next, c_view_operation echo) {
    for (size_t index = 0; index < count; ++index) {
        polyglue_status status = verify_view(run, names[index], "input-output", kind, next, values[index], values[(index + 1) % count]);
        status = status == POLYGLUE_OK ? verify_view(run, names[index], "round-trip", kind, echo, values[index], values[index]) : status;

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}

/* Text that is not valid UTF-8 never reaches the provider, and a provider that returns it fails its call. */
static polyglue_status verify_malformed(const c_run* run) {
    const char* const name = "strings.string.invalid-encoding";
    const polyglue_bytes_view malformed = {c_malformed_text, sizeof(c_malformed_text)};
    polyglue_token answer = POLYGLUE_TOKEN_INIT;
    const polyglue_status sent = pairs_partner_echo_text(run->partner, malformed, &answer, NULL);

    if (sent != POLYGLUE_INVALID_ARGUMENT) {
        return fail(run, name, "input", sent);
    }

    const polyglue_status received = pairs_partner_malformed_text(run->partner, &answer, NULL);

    if (received == POLYGLUE_OK) {
        return fail(run, name, "result", received);
    }

    return passed(run, name, "invalid-values");
}

static polyglue_status verify_bytes(const c_run* run) {
    uint8_t* memory = (uint8_t*)malloc(C_LARGE_SIZE);

    if (!memory) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    c_fill_large(memory);
    const polyglue_bytes_view values[] = {{NULL, 0}, {c_embedded_bytes, sizeof(c_embedded_bytes)}, {memory, C_LARGE_SIZE}};
    const polyglue_status status = verify_views(run, c_bytes_names, values, C_COUNT(values), POLYGLUE_VALUE_BYTES, pairs_partner_next_bytes, pairs_partner_echo_bytes);
    free(memory);
    return status;
}

static polyglue_status verify_text(const c_run* run) {
    return verify_views(run, c_text_names, c_text_values, C_COUNT(c_text_values), POLYGLUE_VALUE_UTF8, pairs_partner_next_text, pairs_partner_echo_text);
}

polyglue_status c_host_verify(polyglue_token partner, const char* provider, char* message, size_t size) {
    typedef polyglue_status (*check)(const c_run* run);
    static const check checks[] = {verify_bool, verify_int8, verify_int16, verify_int32, verify_int64, verify_uint8, verify_uint16, verify_uint32, verify_uint64, verify_float32, verify_float64, verify_text, verify_bytes, verify_malformed};
    const c_run run = {partner, provider, message, size};

    for (size_t index = 0; index < C_COUNT(checks); ++index) {
        const polyglue_status status = checks[index](&run);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}
