#ifndef POLYGLUE_ASYNC_H
#define POLYGLUE_ASYNC_H

#include <polyglue/abi.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(POLYGLUE_CALL* polyglue_async_destroy)(void* data);

typedef struct polyglue_async_payload {
    void* data;
    polyglue_async_destroy destroy;
} polyglue_async_payload;

typedef struct polyglue_async_invocation {
    polyglue_token completion;
    polyglue_token execution;
    const polyglue_abi_header* table;
    void* cookie;
    const void* arguments;
} polyglue_async_invocation;

typedef polyglue_status(POLYGLUE_CALL* polyglue_async_entry)(const polyglue_async_invocation* invocation);

typedef struct polyglue_async_delivery {
    polyglue_token owner;
    polyglue_status status;
    const void* data;
} polyglue_async_delivery;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_binding_validate(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t table_size);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t table_size, polyglue_contract_id operation_contract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_start_observing(polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_observe(polyglue_token operation, polyglue_status* terminal);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_token completion, polyglue_contract_id operation_contract, polyglue_status status, polyglue_async_payload* payload);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_completion_retain(polyglue_token completion, polyglue_token* retained);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, uint8_t* cancelled);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operation_contract, polyglue_async_delivery* delivery);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery);

#ifdef __cplusplus
}
#endif

#endif
