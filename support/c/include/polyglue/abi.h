#ifndef POLYGLUE_ABI_H
#define POLYGLUE_ABI_H

#include <stdint.h>

#if defined(_WIN32)
#define PG_CALL __cdecl
#else
#define PG_CALL
#endif

#if defined(POLYGLUE_SHARED) && defined(_WIN32) && defined(POLYGLUE_BUILDING_RUNTIME)
#define PG_API __declspec(dllexport)
#elif defined(POLYGLUE_SHARED) && defined(_WIN32)
#define PG_API __declspec(dllimport)
#elif defined(POLYGLUE_SHARED) && defined(POLYGLUE_BUILDING_RUNTIME)
#define PG_API __attribute__((visibility("default")))
#else
#define PG_API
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
#define PG_CLOSED_ATTACHMENT 18u
#define PG_CLOSED_REGISTRY 19u
#define PG_MISSING_DEFAULT_SELECTION 20u
#define PG_DUPLICATE_DEFAULT_SELECTION 21u
#define PG_MISSING_SERVICE 22u
#define PG_DUPLICATE_REGISTRATION 23u
#define PG_MISSING_STATIC_BINDING 24u
#define PG_DUPLICATE_STATIC_BINDING 25u
#define PG_UNSUPPORTED_CAPABILITY 26u
#define PG_UNAVAILABLE_PLATFORM 27u
#define PG_WRONG_EXECUTOR 28u
#define PG_UNSUPPORTED_SYNC 29u
#define PG_REENTRANT_WAIT 30u
#define PG_CONVERSION_FAILED 31u
#define PG_PRECISION_LOSS 32u
#define PG_DEADLINE_EXCEEDED 33u
#define PG_STATUS_LAST 33u
#define PG_LEASE_SCOPED 0u
#define PG_LEASE_ONE_SHOT 1u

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

/* A base view lets callers of an inherited interface enter the same provider through the base table. */
typedef struct pg_provider_view {
    pg_contract_id contract;
    const pg_abi_header* table;
} pg_provider_view;

#define PG_PROVIDER_MAX_VIEWS 64u

/* The runtime copies the view array at creation. Each view table must stay valid while the provider lives. */
typedef struct pg_provider_descriptor {
    pg_abi_header header;
    pg_contract_id contract;
    const pg_abi_header* table;
    void* cookie;
    pg_destroy_provider destroy;
    uint32_t view_count;
    const pg_provider_view* views;
} pg_provider_descriptor;

typedef struct pg_provider_call {
    pg_token pin;
    const pg_abi_header* table;
    void* cookie;
} pg_provider_call;

PG_API const char* PG_CALL pg_status_name(pg_status status);

PG_API pg_status PG_CALL pg_context_open(pg_token* control);
PG_API pg_status PG_CALL pg_context_close(pg_token control);
PG_API pg_status PG_CALL pg_context_release(pg_token control);

PG_API pg_status PG_CALL pg_context_await_closed(pg_token control, uint64_t timeout_milliseconds);
PG_API pg_status PG_CALL pg_attachment_close(pg_token attachment);
PG_API pg_status PG_CALL pg_attachment_await_closed(pg_token attachment, uint64_t timeout_milliseconds);
PG_API pg_status PG_CALL pg_attachment_release(pg_token attachment);
PG_API pg_status PG_CALL pg_context_reference(pg_token ticket, pg_token* reference);
PG_API pg_status PG_CALL pg_context_reference_release(pg_token reference);

PG_API pg_status PG_CALL pg_provider_create(pg_token scope, const pg_provider_descriptor* descriptor, pg_token* owner);
PG_API pg_status PG_CALL pg_provider_retain(pg_token owner, pg_token* retained);
PG_API pg_status PG_CALL pg_provider_release(pg_token owner);
PG_API pg_status PG_CALL pg_provider_lease(pg_token owner, uint32_t flags, pg_token* lease);
PG_API pg_status PG_CALL pg_provider_revoke(pg_token lease);
PG_API pg_status PG_CALL pg_provider_enter(pg_token owner, pg_contract_id contract, uint32_t table_size, pg_provider_call* call);
PG_API pg_status PG_CALL pg_provider_leave(pg_token pin);
PG_API pg_status PG_CALL pg_provider_supports(pg_token owner, pg_contract_id contract, uint32_t table_size);

static inline int pg_provider_is_empty(pg_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline pg_status pg_provider_check(pg_token owner) {
    return pg_provider_is_empty(owner) ? PG_INVALID_ARGUMENT : PG_OK;
}

static inline void pg_provider_clear(pg_token* owner) {
    if (!pg_provider_is_empty(*owner)) {
        const pg_token empty = {{0, 0}, 0, 0};
        (void)pg_provider_release(*owner);
        *owner = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
