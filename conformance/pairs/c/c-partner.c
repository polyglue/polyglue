#include <stdlib.h>

#include "c-host.h"
#include "c-tables.h"

#define C_SCALAR_OPERATIONS(name, type)                                                                                          \
    static polyglue_status POLYGLUE_CALL next_##name(void* cookie, type value, type* result, polyglue_error_details** details) { \
        (void)cookie;                                                                                                            \
        (void)details;                                                                                                           \
        return c_##name##_follow(value, result) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;                                        \
    }                                                                                                                            \
                                                                                                                                 \
    static polyglue_status POLYGLUE_CALL echo_##name(void* cookie, type value, type* result, polyglue_error_details** details) { \
        (void)cookie;                                                                                                            \
        (void)details;                                                                                                           \
        *result = value;                                                                                                         \
        return POLYGLUE_OK;                                                                                                      \
    }

C_SCALAR_OPERATIONS(bool, uint8_t)
C_SCALAR_OPERATIONS(int8, int8_t)
C_SCALAR_OPERATIONS(int16, int16_t)
C_SCALAR_OPERATIONS(int32, int32_t)
C_SCALAR_OPERATIONS(int64, int64_t)
C_SCALAR_OPERATIONS(uint8, uint8_t)
C_SCALAR_OPERATIONS(uint16, uint16_t)
C_SCALAR_OPERATIONS(uint32, uint32_t)
C_SCALAR_OPERATIONS(uint64, uint64_t)
C_SCALAR_OPERATIONS(float32, float)
C_SCALAR_OPERATIONS(float64, double)

static polyglue_status POLYGLUE_CALL next_text(void* cookie, polyglue_bytes_view value, pairs_partner_next_text_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;

    for (size_t index = 0; index < C_COUNT(c_text_values); ++index) {
        if (c_view_is(value, c_text_values[index])) {
            return submit(resultCookie, c_text_values[(index + 1) % C_COUNT(c_text_values)]);
        }
    }

    return POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL next_bytes(void* cookie, polyglue_bytes_view value, pairs_partner_next_bytes_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const polyglue_bytes_view empty = {NULL, 0};
    const polyglue_bytes_view embedded = {c_embedded_bytes, sizeof(c_embedded_bytes)};

    if (c_view_is(value, empty)) {
        return submit(resultCookie, embedded);
    }

    uint8_t* memory = (uint8_t*)malloc(C_LARGE_SIZE);

    if (!memory) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    c_fill_large(memory);
    const polyglue_bytes_view large = {memory, C_LARGE_SIZE};
    const polyglue_status status = c_view_is(value, embedded) ? submit(resultCookie, large) : c_view_is(value, large) ? submit(resultCookie, empty)
                                                                                                                      : POLYGLUE_PROVIDER_FAILED;
    free(memory);
    return status;
}

static polyglue_status POLYGLUE_CALL echo_text(void* cookie, polyglue_bytes_view value, pairs_partner_echo_text_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, value);
}

static polyglue_status POLYGLUE_CALL echo_bytes(void* cookie, polyglue_bytes_view value, pairs_partner_echo_bytes_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, value);
}

static polyglue_status POLYGLUE_CALL malformed_text(void* cookie, pairs_partner_malformed_text_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const polyglue_bytes_view malformed = {c_malformed_text, sizeof(c_malformed_text)};
    return submit(resultCookie, malformed);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_partner(polyglue_token* partner) {
    static const pairs_partner_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(pairs_partner_table)},
        next_bool,
        next_int8,
        next_int16,
        next_int32,
        next_int64,
        next_uint8,
        next_uint16,
        next_uint32,
        next_uint64,
        next_float32,
        next_float64,
        next_text,
        next_bytes,
        echo_bool,
        echo_int8,
        echo_int16,
        echo_int32,
        echo_int64,
        echo_uint8,
        echo_uint16,
        echo_uint32,
        echo_uint64,
        echo_float32,
        echo_float64,
        echo_text,
        echo_bytes,
        malformed_text,
    };
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_partner_bind(context, &table, NULL, destroy, partner) : status;
}
