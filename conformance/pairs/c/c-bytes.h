#ifndef CONFORMANCE_PAIRS_C_BYTES_H
#define CONFORMANCE_PAIRS_C_BYTES_H

#include <polyglue/data.h>
#include <polyglue/service.h>

typedef struct c_range {
    int32_t first;
    int32_t size;
} c_range;

static inline polyglue_status POLYGLUE_CALL c_bytes_add(void* cookie, polyglue_bytes_view view) {
    uint32_t* const sum = (uint32_t*)cookie;

    for (uint64_t index = 0; index < view.size; ++index) {
        *sum += view.data[index];
    }

    return POLYGLUE_OK;
}

static inline polyglue_status c_bytes_sum(polyglue_token data, uint32_t* sum) {
    *sum = 0;
    return polyglue_data_read(data, c_bytes_add, sum, NULL);
}

static inline polyglue_status POLYGLUE_CALL c_bytes_fill(void* cookie, polyglue_mutable_bytes_view view) {
    const c_range* const range = (const c_range*)cookie;

    for (int32_t index = 0; index < range->size; ++index) {
        view.data[index] = (uint8_t)(range->first + index);
    }

    return POLYGLUE_OK;
}

/* Creates bytes that count up from the first one. */
static inline polyglue_status c_bytes_create(int32_t first, int32_t size, polyglue_token* data) {
    c_range range = {first, size};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_data_allocate(context, (uint64_t)size, data, NULL);
    }

    return status == POLYGLUE_OK ? polyglue_data_write(*data, c_bytes_fill, &range, NULL) : status;
}

static inline polyglue_status POLYGLUE_CALL c_bytes_compare(void* cookie, polyglue_bytes_view view) {
    const c_range* const range = (const c_range*)cookie;
    int same = view.size == (uint64_t)range->size;

    for (int32_t index = 0; same && index < range->size; ++index) {
        same = view.data[index] == (uint8_t)(range->first + index);
    }

    return same ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

/* Checks that the bytes count up from the first one. */
static inline int c_bytes_are(polyglue_token data, int32_t first, int32_t size) {
    c_range range = {first, size};
    return polyglue_data_read(data, c_bytes_compare, &range, NULL) == POLYGLUE_OK;
}

#endif
