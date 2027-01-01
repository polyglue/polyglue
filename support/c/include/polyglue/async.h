#ifndef POLYGLUE_ASYNC_H
#define POLYGLUE_ASYNC_H

#include <polyglue/abi.h>
#include <polyglue/notification.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The right to finish an async call, which its implementation receives. */
typedef struct polyglue_completion {
    polyglue_token completion;
    polyglue_token execution;
    /* The name of the call in the IDL. */
    const char* operation;
} polyglue_completion;

/* Signals once when the operation has its result. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification, polyglue_error_details** details);
/* Writes the result of a finished operation, whose memory the owner keeps until polyglue_value_release. The owner is NULL for a result without memory of its own, and an operation without a result takes NULL and 0. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_take(polyglue_token operation, void* result, uint64_t size, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation, polyglue_error_details** details);

/* Finishes a call with a borrowed result, which is copied. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_completion completion, const void* result, uint64_t size, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_fail(polyglue_completion completion, polyglue_status status, polyglue_bytes_view message, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_cancelled(polyglue_completion completion, uint8_t* cancelled, polyglue_error_details** details);
/* Signals once when the caller cancels. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_on_cancel(polyglue_completion completion, polyglue_notification* notification, polyglue_error_details** details);
/* Ends the work of a call and gives the completion back. A call that ends without a result fails. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_end(polyglue_completion completion, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Completion = polyglue_completion;

}  // namespace polyglue::abi
#endif

#endif
