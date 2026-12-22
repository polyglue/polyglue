#include <stdlib.h>

#include "c-checks.h"
#include "c-host.h"
#include "c-tables.h"

C_TABLE_CHECK(bool, partner, bool, uint8_t, C_SAME_NUMBER)
C_TABLE_CHECK(int8, partner, int_8, int8_t, C_SAME_NUMBER)
C_TABLE_CHECK(int16, partner, int_16, int16_t, C_SAME_NUMBER)
C_TABLE_CHECK(int32, partner, int_32, int32_t, C_SAME_NUMBER)
C_TABLE_CHECK(int64, partner, int_64, int64_t, C_SAME_NUMBER)
C_TABLE_CHECK(uint8, partner, uint_8, uint8_t, C_SAME_NUMBER)
C_TABLE_CHECK(uint16, partner, uint_16, uint16_t, C_SAME_NUMBER)
C_TABLE_CHECK(uint32, partner, uint_32, uint32_t, C_SAME_NUMBER)
C_TABLE_CHECK(uint64, partner, uint_64, uint64_t, C_SAME_NUMBER)
C_TABLE_CHECK(float32, partner, float_32, float, C_SAME_NUMBER)
C_TABLE_CHECK(float64, partner, float_64, double, C_SAME_NUMBER)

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
    static const c_check checks[] = {verify_bool, verify_int8, verify_int16, verify_int32, verify_int64, verify_uint8, verify_uint16, verify_uint32, verify_uint64, verify_float32, verify_float64, verify_text, verify_bytes, verify_malformed};
    const c_run run = {partner, provider, message, size};
    return run_checks(&run, checks, C_COUNT(checks));
}
