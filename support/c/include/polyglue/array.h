#ifndef POLYGLUE_ARRAY_H
#define POLYGLUE_ARRAY_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_SCALAR_BOOL 3u
#define POLYGLUE_SCALAR_I8 4u
#define POLYGLUE_SCALAR_U8 5u
#define POLYGLUE_SCALAR_I16 6u
#define POLYGLUE_SCALAR_U16 7u
#define POLYGLUE_SCALAR_I32 8u
#define POLYGLUE_SCALAR_U32 9u
#define POLYGLUE_SCALAR_I64 10u
#define POLYGLUE_SCALAR_U64 11u
#define POLYGLUE_SCALAR_F32 12u
#define POLYGLUE_SCALAR_F64 13u

#define POLYGLUE_LIST_BOOL 16u
#define POLYGLUE_LIST_I8 17u
#define POLYGLUE_LIST_U8 18u
#define POLYGLUE_LIST_I16 19u
#define POLYGLUE_LIST_U16 20u
#define POLYGLUE_LIST_I32 21u
#define POLYGLUE_LIST_U32 22u
#define POLYGLUE_LIST_I64 23u
#define POLYGLUE_LIST_U64 24u
#define POLYGLUE_LIST_F32 25u
#define POLYGLUE_LIST_F64 26u

typedef uint32_t polyglue_scalar_kind;

typedef struct polyglue_array_view {
    const void* data;
    uint64_t count;
} polyglue_array_view;

typedef polyglue_status(POLYGLUE_CALL* polyglue_array_reader)(void* cookie, polyglue_array_view view);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_validate(polyglue_scalar_kind kind, polyglue_array_view view);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_copy(polyglue_token scope, polyglue_scalar_kind kind, polyglue_array_view view, polyglue_token* owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_read(polyglue_token owner, polyglue_scalar_kind kind, polyglue_array_reader reader, void* cookie);

#ifdef __cplusplus
}
#endif

#endif
