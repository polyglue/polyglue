#ifndef POLYGLUE_ARRAY_CAPTURE_H
#define POLYGLUE_ARRAY_CAPTURE_H

#include <polyglue/array.h>

#ifdef __cplusplus
extern "C" {
#endif

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_array_measure(polyglue_scalar_kind kind, polyglue_array_view view, uint64_t* total, polyglue_error_details** details);
POLYGLUE_API polyglue_array_view POLYGLUE_CALL polyglue_array_capture(polyglue_scalar_kind kind, polyglue_array_view view, uint8_t** cursor);

#ifdef __cplusplus
}
#endif

#endif
