#ifndef POLYGLUE_VALUE_CAPTURE_H
#define POLYGLUE_VALUE_CAPTURE_H

#include <polyglue/value.h>
#include <string.h>

#define POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES UINT64_C(268435456)
#define POLYGLUE_DEFAULT_MAX_CONTAINER_ELEMENTS UINT64_C(1048576)

static inline polyglue_status polyglue_value_measure(polyglue_value_kind kind, polyglue_bytes_view view, uint64_t* total) {
    if (!total) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const polyglue_status status = polyglue_value_validate(kind, view, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (*total > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES || view.size > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *total += view.size;
    return POLYGLUE_OK;
}

/* The aligned item array of one list, set or map counts against the same limit as the bytes its items own. */
static inline polyglue_status polyglue_items_measure(const void* items, uint64_t count, uint64_t itemSize, uint64_t alignment, uint64_t* total) {
    if (!total || (count != 0 && !items)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (count > POLYGLUE_DEFAULT_MAX_CONTAINER_ELEMENTS || itemSize > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const uint64_t bytes = count * itemSize + alignment;

    if (*total > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES || bytes > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *total += bytes;
    return POLYGLUE_OK;
}

static inline polyglue_bytes_view polyglue_value_capture(polyglue_bytes_view view, uint8_t** cursor) {
    if (view.size == 0) {
        const polyglue_bytes_view empty = {NULL, 0};
        return empty;
    }

    uint8_t* const begin = *cursor;
    memcpy(begin, view.data, (size_t)view.size);
    *cursor += (size_t)view.size;

    const polyglue_bytes_view captured = {begin, view.size};
    return captured;
}

#ifdef __cplusplus
// The C++ names of this header's types and constants.
namespace polyglue::abi {

inline constexpr auto defaultMaxConversionBytes = POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES;
inline constexpr auto defaultMaxContainerElements = POLYGLUE_DEFAULT_MAX_CONTAINER_ELEMENTS;

}  // namespace polyglue::abi
#endif

#endif
