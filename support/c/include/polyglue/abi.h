#ifndef POLYGLUE_ABI_H
#define POLYGLUE_ABI_H

#include <stdint.h>

#if defined(_WIN32)
#define PG_CALL __cdecl
#else
#define PG_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PG_ABI_VERSION 1u
#define PG_OK 0u
#define PG_INVALID_ARGUMENT 1u
#define PG_INVALID_DESCRIPTOR 2u
#define PG_INVALID_ORIGIN 3u
#define PG_STALE_HANDLE 4u
#define PG_WRONG_HANDLE_KIND 5u
#define PG_INCOMPATIBLE_CONTRACT 6u
#define PG_INCOMPATIBLE_ABI 7u
#define PG_CLOSED_CONTEXT 8u
#define PG_INVALID_STATE 9u
#define PG_RESOURCE_EXHAUSTED 10u
#define PG_DRAIN_PENDING 11u
#define PG_INTERNAL_ERROR 12u
#define PG_PROVIDER_FAILED 13u
#define PG_CANCELLED 14u
#define PG_HOST_LOST 15u
#define PG_NOT_READY 16u
#define PG_SCHEDULER_REJECTED 17u

typedef uint32_t pg_status;

typedef struct pg_abi_header {
    uint32_t abi_version;
    uint32_t struct_size;
} pg_abi_header;

typedef struct pg_token {
    uint64_t origin[2];
    uint64_t context;
    uint64_t ticket;
} pg_token;

typedef struct pg_contract_id {
    uint8_t digest[32];
} pg_contract_id;

typedef void(PG_CALL* pg_destroy_provider)(void* cookie);

typedef struct pg_provider_descriptor {
    pg_abi_header header;
    pg_contract_id contract;
    const pg_abi_header* table;
    void* cookie;
    pg_destroy_provider destroy;
} pg_provider_descriptor;

typedef struct pg_provider_call {
    pg_token pin;
    const pg_abi_header* table;
    void* cookie;
} pg_provider_call;

pg_status PG_CALL pg_context_open(pg_token* control);
pg_status PG_CALL pg_context_close(pg_token control);
pg_status PG_CALL pg_context_release(pg_token control);

pg_status PG_CALL pg_provider_create(pg_token control, const pg_provider_descriptor* descriptor, pg_token* owner);
pg_status PG_CALL pg_provider_retain(pg_token owner, pg_token* retained);
pg_status PG_CALL pg_provider_release(pg_token owner);
pg_status PG_CALL pg_provider_enter(pg_token owner, pg_contract_id contract, uint32_t table_size, pg_provider_call* call);
pg_status PG_CALL pg_provider_leave(pg_token pin);

#ifdef __cplusplus
}
#endif

#endif
