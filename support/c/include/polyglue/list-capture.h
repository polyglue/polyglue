#ifndef POLYGLUE_LIST_CAPTURE_H
#define POLYGLUE_LIST_CAPTURE_H

#include <polyglue/list.h>

#ifdef __cplusplus
extern "C" {
#endif

PG_API pg_status PG_CALL pg_list_measure(pg_list_kind kind, pg_list_view view, uint64_t* total);
PG_API pg_list_view PG_CALL pg_list_capture(pg_list_view view, uint8_t** cursor);

typedef pg_status(PG_CALL* pg_list_packed_allocator)(void* cookie, uint64_t size, uint8_t** output);
PG_API pg_status PG_CALL pg_list_pack(pg_list_kind kind, pg_list_view view, pg_list_packed_allocator allocate, void* cookie);
PG_API pg_status PG_CALL pg_list_unpack(pg_list_kind kind, pg_bytes_view bytes, pg_list_reader reader, void* cookie);
PG_API pg_status PG_CALL pg_list_read_packed(pg_token owner, pg_list_kind kind, pg_value_reader reader, void* cookie);

#ifdef __cplusplus
}
#endif

#endif
