#ifndef POLYGLUE_DATA_H
#define POLYGLUE_DATA_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_MAX_OWNED_BUFFER_BYTES UINT64_C(268435456)

typedef struct polyglue_mutable_bytes_view {
    uint8_t* data;
    POLYGLUE_WORD_ALIGN uint64_t size;
} polyglue_mutable_bytes_view;

/* A reference to bytes that several owners share. */
typedef polyglue_token polyglue_data_ref;

typedef void(POLYGLUE_CALL* polyglue_data_deleter)(void* cookie, uint8_t* data, uint64_t size);
typedef polyglue_status(POLYGLUE_CALL* polyglue_data_reader)(void* cookie, polyglue_bytes_view view);
typedef polyglue_status(POLYGLUE_CALL* polyglue_data_writer)(void* cookie, polyglue_mutable_bytes_view view);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_allocate(polyglue_token scope, uint64_t size, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_copy(polyglue_token scope, polyglue_bytes_view bytes, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_adopt(polyglue_token scope, uint8_t* data, uint64_t size, polyglue_data_deleter deleter, void* cookie, polyglue_token* owner, polyglue_error_details** details);
/* Lends bytes the caller owns for one call, read-only or writable. The caller revokes the owner before the call returns, and every owner derived from it then reports POLYGLUE_STALE_HANDLE. A revoke from inside a read or write of the same bytes changes nothing and returns POLYGLUE_REENTRANT_WAIT. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_lend(polyglue_token scope, uint8_t* data, uint64_t size, uint8_t writable, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_revoke(polyglue_token owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_slice(polyglue_token owner, uint64_t offset, uint64_t length, polyglue_token* slice, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_retain(polyglue_token owner, polyglue_token* retained, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_release(polyglue_token owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_size(polyglue_token owner, uint64_t* size, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_read(polyglue_token owner, polyglue_data_reader reader, void* cookie, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_data_write(polyglue_token owner, polyglue_data_writer writer, void* cookie, polyglue_error_details** details);
POLYGLUE_API void POLYGLUE_CALL polyglue_data_copy_count(uint64_t* copies, uint64_t* bytes);

static inline void polyglue_data_clear(polyglue_token* owner) {
    if (!polyglue_provider_is_empty(*owner)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_data_release(*owner, NULL);
        *owner = empty;
    }
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using MutableBytesView = polyglue_mutable_bytes_view;
using DataRef = polyglue_data_ref;
using DataDeleter = polyglue_data_deleter;
using DataReader = polyglue_data_reader;
using DataWriter = polyglue_data_writer;
inline constexpr auto maxOwnedBufferBytes = POLYGLUE_MAX_OWNED_BUFFER_BYTES;

}  // namespace polyglue::abi
#endif

#endif
