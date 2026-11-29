#ifndef POLYGLUE_VALUE_CAPTURE_H
#define POLYGLUE_VALUE_CAPTURE_H

#include <polyglue/value.h>

#include <string.h>

#define PG_DEFAULT_MAX_CONVERSION_BYTES UINT64_C(268435456)

static inline pg_status pg_value_measure(pg_value_kind kind, pg_bytes_view view, uint64_t* total) {
    const pg_status status = pg_value_validate(kind, view);

    if (status != PG_OK) {
        return status;
    }

    if (*total > PG_DEFAULT_MAX_CONVERSION_BYTES || view.size > PG_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return PG_RESOURCE_EXHAUSTED;
    }

    *total += view.size;
    return PG_OK;
}

static inline pg_bytes_view pg_value_capture(pg_bytes_view view, uint8_t** cursor) {
    if (view.size == 0) {
        const pg_bytes_view empty = {NULL, 0};
        return empty;
    }

    uint8_t* const begin = *cursor;
    memcpy(begin, view.data, (size_t)view.size);
    *cursor += (size_t)view.size;

    const pg_bytes_view captured = {begin, view.size};
    return captured;
}

#endif
