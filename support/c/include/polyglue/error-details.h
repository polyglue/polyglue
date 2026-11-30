#ifndef POLYGLUE_ERROR_DETAILS_H
#define POLYGLUE_ERROR_DETAILS_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_MAX_ERROR_DETAIL_BYTES UINT64_C(4096)

typedef struct polyglue_error_details polyglue_error_details;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_error_details_create(polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_error_details_code(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_operation(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_phase(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_message(const polyglue_error_details* details);
POLYGLUE_API void POLYGLUE_CALL polyglue_error_details_destroy(polyglue_error_details* details);

#ifdef __cplusplus
}
#endif

#endif
