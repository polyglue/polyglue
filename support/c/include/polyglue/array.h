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

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_validate(polyglue_scalar_kind kind, polyglue_array_view view, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_copy(polyglue_token scope, polyglue_scalar_kind kind, polyglue_array_view view, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_read(polyglue_token owner, polyglue_scalar_kind kind, polyglue_array_reader reader, void* cookie, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using ArrayView = polyglue_array_view;
using ArrayReader = polyglue_array_reader;
using ScalarKind = polyglue_scalar_kind;
inline constexpr auto scalarBool = POLYGLUE_SCALAR_BOOL;
inline constexpr auto scalarI8 = POLYGLUE_SCALAR_I8;
inline constexpr auto scalarU8 = POLYGLUE_SCALAR_U8;
inline constexpr auto scalarI16 = POLYGLUE_SCALAR_I16;
inline constexpr auto scalarU16 = POLYGLUE_SCALAR_U16;
inline constexpr auto scalarI32 = POLYGLUE_SCALAR_I32;
inline constexpr auto scalarU32 = POLYGLUE_SCALAR_U32;
inline constexpr auto scalarI64 = POLYGLUE_SCALAR_I64;
inline constexpr auto scalarU64 = POLYGLUE_SCALAR_U64;
inline constexpr auto scalarF32 = POLYGLUE_SCALAR_F32;
inline constexpr auto scalarF64 = POLYGLUE_SCALAR_F64;
inline constexpr auto listBool = POLYGLUE_LIST_BOOL;
inline constexpr auto listI8 = POLYGLUE_LIST_I8;
inline constexpr auto listU8 = POLYGLUE_LIST_U8;
inline constexpr auto listI16 = POLYGLUE_LIST_I16;
inline constexpr auto listU16 = POLYGLUE_LIST_U16;
inline constexpr auto listI32 = POLYGLUE_LIST_I32;
inline constexpr auto listU32 = POLYGLUE_LIST_U32;
inline constexpr auto listI64 = POLYGLUE_LIST_I64;
inline constexpr auto listU64 = POLYGLUE_LIST_U64;
inline constexpr auto listF32 = POLYGLUE_LIST_F32;
inline constexpr auto listF64 = POLYGLUE_LIST_F64;

}  // namespace polyglue::abi
#endif

#endif
