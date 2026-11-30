#ifndef POLYGLUE_EXECUTOR_H
#define POLYGLUE_EXECUTOR_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_MAX_EXECUTOR_NAME_BYTES UINT64_C(64)

typedef struct pg_task {
    void* data;
    void(PG_CALL* run)(void* data);
    void(PG_CALL* abandon)(void* data);
} pg_task;

typedef struct pg_executor {
    pg_abi_header header;
    void* cookie;
    uint8_t(PG_CALL* is_current)(void* cookie);
    pg_status(PG_CALL* submit)(void* cookie, pg_task task);
    void(PG_CALL* destroy)(void* cookie);
} pg_executor;

PG_API pg_status PG_CALL pg_context_attach(pg_token scope, const pg_executor* owner, pg_token* attachment);
PG_API pg_status PG_CALL pg_attachment_bind_executor(pg_token attachment, pg_bytes_view name, const pg_executor* executor);
PG_API pg_status PG_CALL pg_attachment_is_current(pg_token attachment, pg_bytes_view name, uint8_t* current);
PG_API pg_status PG_CALL pg_attachment_submit(pg_token attachment, pg_bytes_view name, pg_task task);

#ifdef __cplusplus
}
#endif

#endif
