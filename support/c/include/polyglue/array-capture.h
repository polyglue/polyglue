#ifndef POLYGLUE_ARRAY_CAPTURE_H
#define POLYGLUE_ARRAY_CAPTURE_H

#include <polyglue/array.h>

#ifdef __cplusplus
extern "C" {
#endif

PG_API pg_status PG_CALL pg_array_measure(pg_scalar_kind kind, pg_array_view view, uint64_t* total);
PG_API pg_array_view PG_CALL pg_array_capture(pg_scalar_kind kind, pg_array_view view, uint8_t** cursor);

#ifdef __cplusplus
}
#endif

#endif
