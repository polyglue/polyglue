#ifndef POLYGLUE_VALUE_H
#define POLYGLUE_VALUE_H

#include <polyglue/abi.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_VALUE_BYTES 1u
#define POLYGLUE_VALUE_UTF8 2u
#define POLYGLUE_DEFAULT_MAX_VALUE_BYTES UINT64_C(67108864)

typedef uint32_t polyglue_value_kind;

typedef struct polyglue_bytes_view {
    const uint8_t* data;
    POLYGLUE_WORD_ALIGN uint64_t size;
} polyglue_bytes_view;

/* A list, a set or an array. The items have the C type of its element, whose name the generated header states. */
typedef struct polyglue_list {
    const void* items;
    uint64_t count;
} polyglue_list;

/* A map, whose key and value at one position belong together. */
typedef struct polyglue_map {
    const void* keys;
    const void* values;
    uint64_t count;
} polyglue_map;

/* A business result: its success value, or its error when failed is 1. */
typedef struct polyglue_result {
    uint32_t failed;
    const void* value;
} polyglue_result;

/* Where a table function submits its result. */
typedef struct polyglue_reply polyglue_reply;

typedef void(POLYGLUE_CALL* polyglue_destroy)(void* data);

/* An envelope that owns the data of a call, a result, a stream item or a value. The size is the bytes of the allocation, which count while the envelope waits in a queue, and an envelope without data has the size 0. */
typedef struct polyglue_payload {
    void* data;
    polyglue_destroy destroy;
    POLYGLUE_WORD_ALIGN uint64_t size;
} polyglue_payload;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_validate(polyglue_value_kind kind, polyglue_bytes_view view, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_release(polyglue_token owner, polyglue_error_details** details);

/* Gives an allocation the owner that polyglue_value_release frees. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_adopt(polyglue_token scope, polyglue_payload* memory, polyglue_token* owner, polyglue_error_details** details);

/* Answers a call from a table function with a borrowed result, which is copied. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_submit(polyglue_reply* reply, const void* result, uint64_t size, polyglue_error_details** details);
/* Fails a call from a table function with a message for its caller, and returns the status. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_fail(polyglue_status status, polyglue_bytes_view message, polyglue_error_details** details);

/* A view of a NUL-terminated UTF-8 text. */
static inline polyglue_bytes_view polyglue_text(const char* text) {
    const polyglue_bytes_view view = {(const uint8_t*)text, text ? (uint64_t)strlen(text) : 0};
    return view;
}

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
using List = polyglue_list;
using Map = polyglue_map;
using Result = polyglue_result;
using Reply = polyglue_reply;
using Payload = polyglue_payload;
using Destroy = polyglue_destroy;
using ValueKind = polyglue_value_kind;
inline constexpr auto valueBytes = POLYGLUE_VALUE_BYTES;
inline constexpr auto valueUtf8 = POLYGLUE_VALUE_UTF8;
inline constexpr auto defaultMaxValueBytes = POLYGLUE_DEFAULT_MAX_VALUE_BYTES;

}  // namespace polyglue::abi
#endif

#endif
