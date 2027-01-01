#include <pairs/partner.h>
#include <stdlib.h>

#include "c-host.h"
#include "c-operations.h"
#include "c-tables.h"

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

static polyglue_status next_text(void* cookie, polyglue_bytes_view value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;

    for (size_t index = 0; index < C_COUNT(c_text_values); ++index) {
        if (c_view_is(value, c_text_values[index])) {
            return polyglue_submit(reply, &c_text_values[(index + 1) % C_COUNT(c_text_values)], sizeof(polyglue_bytes_view), details);
        }
    }

    return c_refuse(details);
}

static polyglue_status next_bytes(void* cookie, polyglue_bytes_view value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    uint8_t* memory = (uint8_t*)malloc(C_LARGE_SIZE);

    if (!memory) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    c_fill_large(memory);
    const polyglue_bytes_view values[] = {{NULL, 0}, {c_embedded_bytes, sizeof(c_embedded_bytes)}, {memory, C_LARGE_SIZE}};
    size_t index = 0;

    while (index < C_COUNT(values) && !c_view_is(value, values[index])) {
        ++index;
    }

    const polyglue_status status = index < C_COUNT(values) ? polyglue_submit(reply, &values[(index + 1) % C_COUNT(values)], sizeof(values[0]), details) : c_refuse(details);
    free(memory);
    return status;
}

/* Text and bytes have the same form in C. */
static polyglue_status echo_view(void* cookie, polyglue_bytes_view value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status malformed_text(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_bytes_view malformed = {c_malformed_text, sizeof(c_malformed_text)};
    return polyglue_submit(reply, &malformed, sizeof(malformed), details);
}

polyglue_status c_host_partner(polyglue_token* partner) {
    static const pairs_partner_table table = {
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
        echo_view,
        echo_view,
        malformed_text,
    };
    return pairs_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
