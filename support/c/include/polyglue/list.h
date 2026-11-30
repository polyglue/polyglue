#ifndef POLYGLUE_LIST_H
#define POLYGLUE_LIST_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_LIST_UTF8 14u
#define PG_LIST_BYTES 15u

typedef uint32_t pg_list_kind;

typedef struct pg_list_view {
    const pg_bytes_view* elements;
    uint64_t count;
} pg_list_view;

typedef struct pg_list_access pg_list_access;
typedef pg_status(PG_CALL* pg_list_reader)(void* cookie, const pg_list_access* access);

PG_API pg_status PG_CALL pg_list_payload_limit(uint64_t count, uint64_t* limit);
PG_API pg_status PG_CALL pg_list_validate(pg_list_kind kind, pg_list_view view);
PG_API pg_status PG_CALL pg_list_copy(pg_token scope, pg_list_kind kind, pg_list_view view, pg_token* owner);
PG_API pg_status PG_CALL pg_list_read(pg_token owner, pg_list_kind kind, pg_list_reader reader, void* cookie);
PG_API uint64_t PG_CALL pg_list_count(const pg_list_access* access);
PG_API pg_status PG_CALL pg_list_get(const pg_list_access* access, uint64_t index, pg_bytes_view* item);

#ifdef __cplusplus
}
#endif

#endif
