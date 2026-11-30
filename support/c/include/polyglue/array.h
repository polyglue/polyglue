#ifndef POLYGLUE_ARRAY_H
#define POLYGLUE_ARRAY_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_SCALAR_BOOL 3u
#define PG_SCALAR_I8 4u
#define PG_SCALAR_U8 5u
#define PG_SCALAR_I16 6u
#define PG_SCALAR_U16 7u
#define PG_SCALAR_I32 8u
#define PG_SCALAR_U32 9u
#define PG_SCALAR_I64 10u
#define PG_SCALAR_U64 11u
#define PG_SCALAR_F32 12u
#define PG_SCALAR_F64 13u

#define PG_LIST_BOOL 16u
#define PG_LIST_I8 17u
#define PG_LIST_U8 18u
#define PG_LIST_I16 19u
#define PG_LIST_U16 20u
#define PG_LIST_I32 21u
#define PG_LIST_U32 22u
#define PG_LIST_I64 23u
#define PG_LIST_U64 24u
#define PG_LIST_F32 25u
#define PG_LIST_F64 26u

typedef uint32_t pg_scalar_kind;

typedef struct pg_array_view {
    const void* data;
    uint64_t count;
} pg_array_view;

typedef pg_status(PG_CALL* pg_array_reader)(void* cookie, pg_array_view view);

PG_API pg_status PG_CALL pg_array_validate(pg_scalar_kind kind, pg_array_view view);
PG_API pg_status PG_CALL pg_array_copy(pg_token scope, pg_scalar_kind kind, pg_array_view view, pg_token* owner);
PG_API pg_status PG_CALL pg_array_read(pg_token owner, pg_scalar_kind kind, pg_array_reader reader, void* cookie);

#ifdef __cplusplus
}
#endif

#endif
