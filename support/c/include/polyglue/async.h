#ifndef POLYGLUE_ASYNC_H
#define POLYGLUE_ASYNC_H

#include <polyglue/abi.h>
#include <polyglue/notification.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void(PG_CALL* pg_async_destroy)(void* data);

typedef struct pg_async_payload {
    void* data;
    pg_async_destroy destroy;
} pg_async_payload;

typedef struct pg_async_invocation {
    pg_token completion;
    pg_token execution;
    const pg_abi_header* table;
    void* cookie;
    const void* arguments;
} pg_async_invocation;

typedef pg_status(PG_CALL* pg_async_entry)(const pg_async_invocation* invocation);

typedef struct pg_async_delivery {
    pg_token owner;
    pg_status status;
    const void* data;
} pg_async_delivery;

PG_API pg_status PG_CALL pg_async_binding_validate(pg_token control, pg_token provider, pg_contract_id contract, uint32_t table_size);
PG_API pg_status PG_CALL pg_async_prepare(pg_token control, pg_token provider, pg_contract_id contract, uint32_t table_size, pg_contract_id operation_contract, pg_async_entry entry, pg_async_payload* arguments, pg_token* prepared);
PG_API pg_status PG_CALL pg_async_start(pg_token prepared, pg_token* operation);
PG_API pg_status PG_CALL pg_async_start_observing(pg_token prepared, pg_token cancellation, pg_token* operation);
PG_API pg_status PG_CALL pg_async_prepared_release(pg_token prepared);

PG_API pg_status PG_CALL pg_async_cancel(pg_token operation);
PG_API pg_status PG_CALL pg_async_observe(pg_token operation, pg_status* terminal);
PG_API pg_status PG_CALL pg_async_watch(pg_token operation, pg_notification* notification);
PG_API pg_status PG_CALL pg_async_operation_release(pg_token operation);

PG_API pg_status PG_CALL pg_async_complete(pg_token completion, pg_contract_id operation_contract, pg_status status, pg_async_payload* payload);
PG_API pg_status PG_CALL pg_async_completion_retain(pg_token completion, pg_token* retained);
PG_API pg_status PG_CALL pg_async_completion_release(pg_token completion);

PG_API pg_status PG_CALL pg_async_execution_cancelled(pg_token execution, uint8_t* cancelled);
PG_API pg_status PG_CALL pg_async_execution_end(pg_token execution);
PG_API pg_status PG_CALL pg_async_execution_release(pg_token execution);

PG_API pg_status PG_CALL pg_async_delivery_claim(pg_token operation, pg_contract_id operation_contract, pg_async_delivery* delivery);
PG_API pg_status PG_CALL pg_async_delivery_commit(pg_token delivery, pg_status materialized);
PG_API pg_status PG_CALL pg_async_delivery_release(pg_token delivery);

#ifdef __cplusplus
}
#endif

#endif
