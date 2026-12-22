#ifndef POLYGLUE_VALUE_H
#define POLYGLUE_VALUE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_VALUE_BYTES 1u
#define POLYGLUE_VALUE_UTF8 2u
#define POLYGLUE_DEFAULT_MAX_VALUE_BYTES UINT64_C(67108864)

typedef uint32_t polyglue_value_kind;

typedef struct polyglue_bytes_view {
    const uint8_t* data;
    uint64_t size;
} polyglue_bytes_view;

typedef polyglue_status(POLYGLUE_CALL* polyglue_value_reader)(void* cookie, polyglue_bytes_view view);

static inline uint64_t polyglue_value_default_limit(void) {
    return POLYGLUE_DEFAULT_MAX_VALUE_BYTES;
}

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_validate(polyglue_value_kind kind, polyglue_bytes_view view, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_copy(polyglue_token scope, polyglue_value_kind kind, polyglue_bytes_view view, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_read(polyglue_token owner, polyglue_value_kind kind, polyglue_value_reader reader, void* cookie, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_release(polyglue_token owner, polyglue_error_details** details);

static inline int polyglue_value_is_empty(polyglue_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline void polyglue_value_clear(polyglue_token* owner) {
    if (!polyglue_value_is_empty(*owner)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_value_release(*owner, NULL);
        *owner = empty;
    }
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using BytesView = polyglue_bytes_view;
using ValueReader = polyglue_value_reader;
using ValueKind = polyglue_value_kind;
inline constexpr auto valueBytes = POLYGLUE_VALUE_BYTES;
inline constexpr auto valueUtf8 = POLYGLUE_VALUE_UTF8;
inline constexpr auto defaultMaxValueBytes = POLYGLUE_DEFAULT_MAX_VALUE_BYTES;

}  // namespace polyglue::abi
#endif

#endif
