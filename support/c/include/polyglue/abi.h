#ifndef POLYGLUE_ABI_H
#define POLYGLUE_ABI_H

#include <stdint.h>

#if defined(_WIN32)
#define POLYGLUE_CALL __cdecl
#else
#define POLYGLUE_CALL
#endif

#if defined(POLYGLUE_SHARED) && defined(_WIN32) && defined(POLYGLUE_BUILDING_RUNTIME)
#define POLYGLUE_API __declspec(dllexport)
#elif defined(POLYGLUE_SHARED) && defined(_WIN32)
#define POLYGLUE_API __declspec(dllimport)
#elif defined(POLYGLUE_SHARED) && defined(POLYGLUE_BUILDING_RUNTIME)
#define POLYGLUE_API __attribute__((visibility("default")))
#else
#define POLYGLUE_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_ABI_VERSION 1u
#define POLYGLUE_OK 0u
#define POLYGLUE_INVALID_ARGUMENT 1u
#define POLYGLUE_INVALID_DESCRIPTOR 2u
#define POLYGLUE_INVALID_ORIGIN 3u
#define POLYGLUE_STALE_HANDLE 4u
#define POLYGLUE_WRONG_HANDLE_KIND 5u
#define POLYGLUE_INCOMPATIBLE_CONTRACT 6u
#define POLYGLUE_INCOMPATIBLE_ABI 7u
#define POLYGLUE_CLOSED_CONTEXT 8u
#define POLYGLUE_INVALID_STATE 9u
#define POLYGLUE_RESOURCE_EXHAUSTED 10u
#define POLYGLUE_DRAIN_PENDING 11u
#define POLYGLUE_INTERNAL_ERROR 12u
#define POLYGLUE_PROVIDER_FAILED 13u
#define POLYGLUE_CANCELLED 14u
#define POLYGLUE_HOST_LOST 15u
#define POLYGLUE_NOT_READY 16u
#define POLYGLUE_SCHEDULER_REJECTED 17u
#define POLYGLUE_CLOSED_ATTACHMENT 18u
#define POLYGLUE_CLOSED_REGISTRY 19u
#define POLYGLUE_MISSING_DEFAULT_SELECTION 20u
#define POLYGLUE_DUPLICATE_DEFAULT_SELECTION 21u
#define POLYGLUE_MISSING_SERVICE 22u
#define POLYGLUE_DUPLICATE_REGISTRATION 23u
#define POLYGLUE_MISSING_STATIC_BINDING 24u
#define POLYGLUE_DUPLICATE_STATIC_BINDING 25u
#define POLYGLUE_UNSUPPORTED_CAPABILITY 26u
#define POLYGLUE_UNAVAILABLE_PLATFORM 27u
#define POLYGLUE_WRONG_EXECUTOR 28u
#define POLYGLUE_UNSUPPORTED_SYNC 29u
#define POLYGLUE_REENTRANT_WAIT 30u
#define POLYGLUE_CONVERSION_FAILED 31u
#define POLYGLUE_PRECISION_LOSS 32u
#define POLYGLUE_DEADLINE_EXCEEDED 33u
#define POLYGLUE_STATUS_LAST 33u
#define POLYGLUE_LEASE_SCOPED 0u
#define POLYGLUE_LEASE_ONE_SHOT 1u

typedef uint32_t polyglue_status;

typedef struct polyglue_abi_header {
    uint32_t abi_version;
    uint32_t struct_size;
} polyglue_abi_header;

typedef struct polyglue_token {
    uint64_t origin[2];
    uint64_t context;
    uint64_t ticket;
} polyglue_token;

typedef struct polyglue_contract_id {
    uint8_t digest[32];
} polyglue_contract_id;

typedef void(POLYGLUE_CALL* polyglue_destroy_provider)(void* cookie);

/* A base view lets callers of an inherited interface enter the same provider through the base table. */
typedef struct polyglue_provider_view {
    polyglue_contract_id contract;
    const polyglue_abi_header* table;
} polyglue_provider_view;

#define POLYGLUE_PROVIDER_MAX_VIEWS 64u

/* The runtime copies the view array at creation. Each view table must stay valid while the provider lives. */
typedef struct polyglue_provider_descriptor {
    polyglue_abi_header header;
    polyglue_contract_id contract;
    const polyglue_abi_header* table;
    void* cookie;
    polyglue_destroy_provider destroy;
    uint32_t view_count;
    const polyglue_provider_view* views;
} polyglue_provider_descriptor;

typedef struct polyglue_provider_call {
    polyglue_token pin;
    const polyglue_abi_header* table;
    void* cookie;
} polyglue_provider_call;

POLYGLUE_API const char* POLYGLUE_CALL polyglue_status_name(polyglue_status status);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_open(polyglue_token* control);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeout_milliseconds);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeout_milliseconds);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t table_size, polyglue_provider_call* call);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t table_size);

static inline int polyglue_provider_is_empty(polyglue_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline polyglue_status polyglue_provider_check(polyglue_token owner) {
    return polyglue_provider_is_empty(owner) ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
}

static inline void polyglue_provider_clear(polyglue_token* owner) {
    if (!polyglue_provider_is_empty(*owner)) {
        const polyglue_token empty = {{0, 0}, 0, 0};
        (void)polyglue_provider_release(*owner);
        *owner = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
