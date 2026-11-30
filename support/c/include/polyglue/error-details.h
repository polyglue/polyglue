#ifndef POLYGLUE_ERROR_DETAILS_H
#define POLYGLUE_ERROR_DETAILS_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_MAX_ERROR_DETAIL_BYTES UINT64_C(4096)

typedef struct pg_error_details pg_error_details;

PG_API pg_status PG_CALL pg_error_details_create(pg_status code, pg_bytes_view operation, pg_bytes_view phase, pg_bytes_view message, pg_error_details** details);
PG_API pg_status PG_CALL pg_error_details_code(const pg_error_details* details);
PG_API pg_bytes_view PG_CALL pg_error_details_operation(const pg_error_details* details);
PG_API pg_bytes_view PG_CALL pg_error_details_phase(const pg_error_details* details);
PG_API pg_bytes_view PG_CALL pg_error_details_message(const pg_error_details* details);
PG_API void PG_CALL pg_error_details_destroy(pg_error_details* details);

#ifdef __cplusplus
}
#endif

#endif
