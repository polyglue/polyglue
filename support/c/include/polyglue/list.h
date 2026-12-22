#ifndef POLYGLUE_LIST_H
#define POLYGLUE_LIST_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_LIST_UTF8 14u
#define POLYGLUE_LIST_BYTES 15u

typedef uint32_t polyglue_list_kind;

typedef struct polyglue_list_view {
    const polyglue_bytes_view* elements;
    uint64_t count;
} polyglue_list_view;

typedef struct polyglue_list_access polyglue_list_access;
typedef polyglue_status(POLYGLUE_CALL* polyglue_list_reader)(void* cookie, const polyglue_list_access* access);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_payload_limit(uint64_t count, uint64_t* limit, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_validate(polyglue_list_kind kind, polyglue_list_view view, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_copy(polyglue_token scope, polyglue_list_kind kind, polyglue_list_view view, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_read(polyglue_token owner, polyglue_list_kind kind, polyglue_list_reader reader, void* cookie, polyglue_error_details** details);
POLYGLUE_API uint64_t POLYGLUE_CALL polyglue_list_count(const polyglue_list_access* access);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_get(const polyglue_list_access* access, uint64_t index, polyglue_bytes_view* item, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using ListView = polyglue_list_view;
using ListReader = polyglue_list_reader;
using ListKind = polyglue_list_kind;
using ListAccess = polyglue_list_access;
inline constexpr auto listUtf8 = POLYGLUE_LIST_UTF8;
inline constexpr auto listBytes = POLYGLUE_LIST_BYTES;

}  // namespace polyglue::abi
#endif

#endif
