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

#define PG_ABI_VERSION UINT32_C(1)
#define PG_OK UINT32_C(0)
#define PG_INVALID_ARGUMENT UINT32_C(1)
#define PG_INVALID_DESCRIPTOR UINT32_C(2)
#define PG_INVALID_ORIGIN UINT32_C(3)
#define PG_STALE_HANDLE UINT32_C(4)
#define PG_WRONG_HANDLE_KIND UINT32_C(5)
#define PG_INCOMPATIBLE_CONTRACT UINT32_C(6)
#define PG_INCOMPATIBLE_ABI UINT32_C(7)
#define PG_CLOSED_CONTEXT UINT32_C(8)
#define PG_INVALID_STATE UINT32_C(9)
#define PG_RESOURCE_EXHAUSTED UINT32_C(10)
#define PG_DRAIN_PENDING UINT32_C(11)
#define PG_INTERNAL_ERROR UINT32_C(12)
#define PG_PROVIDER_FAILED UINT32_C(13)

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
