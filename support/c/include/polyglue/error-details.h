#ifndef POLYGLUE_ERROR_DETAILS_H
#define POLYGLUE_ERROR_DETAILS_H

#include <polyglue/value.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_MAX_ERROR_DETAIL_BYTES UINT64_C(4096)

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_error_details_create(polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_error_details_code(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_operation(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_phase(const polyglue_error_details* details);
POLYGLUE_API polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_message(const polyglue_error_details* details);
POLYGLUE_API void POLYGLUE_CALL polyglue_error_details_destroy(polyglue_error_details* details);

/* Copies details into an optional output with the same rules as polyglue_error_details_publish, for a caller that must keep details it only borrows. */
POLYGLUE_API void POLYGLUE_CALL polyglue_error_details_copy(const polyglue_error_details* source, polyglue_error_details** details);

/* Publishes details for a failed call into an optional output. Nothing happens when the output is NULL, already holds details from a nested call, or the code is success. A message longer than the limit is cut at a UTF-8 boundary, invalid UTF-8 is replaced by the status name, and failing to allocate leaves the output empty, so the caller always keeps its original status. */
POLYGLUE_API void POLYGLUE_CALL polyglue_error_details_publish(polyglue_error_details** details, polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message);

/* A view of a NUL-terminated UTF-8 text, for generated callers that name their operation and phase. */
static inline polyglue_bytes_view polyglue_error_text(const char* text) {
    polyglue_bytes_view view;
    view.data = (const uint8_t*)text;
    view.size = text ? (uint64_t)strlen(text) : 0;
    return view;
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

inline constexpr auto maxErrorDetailBytes = POLYGLUE_MAX_ERROR_DETAIL_BYTES;

}  // namespace polyglue::abi
#endif

#endif
