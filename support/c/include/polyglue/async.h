#ifndef POLYGLUE_ASYNC_H
#define POLYGLUE_ASYNC_H

#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(POLYGLUE_CALL* polyglue_async_destroy)(void* data);

/* An envelope that owns the data of a call, a result or a stream item. The size is the bytes of the allocation, which count while the envelope waits in a queue, and an envelope without data has the size 0. */
typedef struct polyglue_async_payload {
    void* data;
    polyglue_async_destroy destroy;
    uint64_t size;
} polyglue_async_payload;

typedef struct polyglue_async_invocation {
    polyglue_token completion;
    polyglue_token execution;
    const polyglue_abi_header* table;
    void* cookie;
    const void* arguments;
} polyglue_async_invocation;

typedef polyglue_status(POLYGLUE_CALL* polyglue_async_entry)(const polyglue_async_invocation* invocation);

/* A claimed delivery. On success data points to the result. On failure data is NULL, or points to the polyglue_error_details the provider published with polyglue_async_fail, which stay valid until the delivery is released. */
typedef struct polyglue_async_delivery {
    polyglue_token owner;
    polyglue_status status;
    const void* data;
} polyglue_async_delivery;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_binding_validate(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t tableSize, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_start_observing(polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_observe(polyglue_token operation, polyglue_status* terminal, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload* payload, polyglue_error_details** details);
/* Fails an operation with owned error details whose code is the failure status. The call takes the details in every case, including when it fails. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_fail(polyglue_token completion, polyglue_contract_id operationContract, polyglue_error_details* failure, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_completion_retain(polyglue_token completion, polyglue_token* retained, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, uint8_t* cancelled, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_watch(polyglue_token execution, polyglue_notification* notification, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery* delivery, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using AsyncPayload = polyglue_async_payload;
using AsyncInvocation = polyglue_async_invocation;
using AsyncDelivery = polyglue_async_delivery;
using AsyncDestroy = polyglue_async_destroy;
using AsyncEntry = polyglue_async_entry;

}  // namespace polyglue::abi
#endif

#endif
