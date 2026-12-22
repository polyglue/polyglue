#ifndef POLYGLUE_LIST_CAPTURE_H
#define POLYGLUE_LIST_CAPTURE_H

#include <polyglue/list.h>

#ifdef __cplusplus
extern "C" {
#endif

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_measure(polyglue_list_kind kind, polyglue_list_view view, uint64_t* total, polyglue_error_details** details);
POLYGLUE_API polyglue_list_view POLYGLUE_CALL polyglue_list_capture(polyglue_list_view view, uint8_t** cursor);

typedef polyglue_status(POLYGLUE_CALL* polyglue_list_packed_allocator)(void* cookie, uint64_t size, uint8_t** output);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_pack(polyglue_list_kind kind, polyglue_list_view view, polyglue_list_packed_allocator allocate, void* cookie, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_unpack(polyglue_list_kind kind, polyglue_bytes_view bytes, polyglue_list_reader reader, void* cookie, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_list_read_packed(polyglue_token owner, polyglue_list_kind kind, polyglue_value_reader reader, void* cookie, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using ListPackedAllocator = polyglue_list_packed_allocator;

}  // namespace polyglue::abi
#endif

#endif
