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

#define POLYGLUE_ABI_VERSION 2u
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
#define POLYGLUE_MISSING_SERVICE 19u
#define POLYGLUE_MISSING_STATIC_BINDING 20u
#define POLYGLUE_DUPLICATE_STATIC_BINDING 21u
#define POLYGLUE_UNSUPPORTED_CAPABILITY 22u
#define POLYGLUE_UNAVAILABLE_PLATFORM 23u
#define POLYGLUE_WRONG_EXECUTOR 24u
#define POLYGLUE_UNSUPPORTED_SYNC 25u
#define POLYGLUE_REENTRANT_WAIT 26u
#define POLYGLUE_CONVERSION_FAILED 27u
#define POLYGLUE_PRECISION_LOSS 28u
#define POLYGLUE_DEADLINE_EXCEEDED 29u
#define POLYGLUE_MISSING_BINARY 30u
#define POLYGLUE_STATUS_LAST 30u
#define POLYGLUE_LEASE_SCOPED 0u
#define POLYGLUE_LEASE_ONE_SHOT 1u

typedef uint32_t polyglue_status;

typedef struct polyglue_abi_header {
    uint32_t abiVersion;
    uint32_t structSize;
} polyglue_abi_header;

typedef struct polyglue_token {
    uint64_t origin[2];
    uint64_t context;
    uint64_t ticket;
} polyglue_token;

/* An empty token. Initialize every token a call fills in with it, such as polyglue_token cart = POLYGLUE_TOKEN_INIT. */
#define POLYGLUE_TOKEN_INIT {{0, 0}, 0, 0}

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
    uint32_t viewCount;
    const polyglue_provider_view* views;
} polyglue_provider_descriptor;

typedef struct polyglue_provider_call {
    polyglue_token pin;
    const polyglue_abi_header* table;
    void* cookie;
} polyglue_provider_call;

// A limit is unset when isSet is zero. A set limit is a positive maximum, because zero has no meaning of its own.
typedef struct polyglue_limit {
    uint32_t isSet;
    uint32_t reserved;
    uint64_t maximum;
} polyglue_limit;

// Each limit bounds the live objects of one kind in the context. A creation beyond a limit fails with POLYGLUE_RESOURCE_EXHAUSTED.
typedef struct polyglue_context_options {
    polyglue_abi_header header;
    polyglue_limit providers;
    polyglue_limit operations;
    polyglue_limit cancellations;
    polyglue_limit values;
    polyglue_limit references;
    polyglue_limit attachments;
    polyglue_limit streams;
    polyglue_limit data;
} polyglue_context_options;

POLYGLUE_API const char* POLYGLUE_CALL polyglue_status_name(polyglue_status status);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_open(const polyglue_context_options* options, polyglue_token* control);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeoutMilliseconds);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeoutMilliseconds);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease);
/* A weak reference names a provider without keeping it alive. An upgrade sets present to 1 and returns a new owner, or sets it to 0 once every owner has gone. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_weaken(polyglue_token owner, polyglue_token* weak);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_upgrade(polyglue_token weak, polyglue_token* owner, uint32_t* present);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_retain(polyglue_token weak, polyglue_token* retained);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_release(polyglue_token weak);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease);
/* Owned details of a failed call. polyglue/error-details.h declares the functions that read and destroy them. */
typedef struct polyglue_error_details polyglue_error_details;

/* Admits a call and pins its implementation. When the call reaches the empty slot of a service whose implementation the IDL names, admission creates it first, and a failed creation publishes what happened and what to do into the optional details output. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize);

static inline int polyglue_provider_is_empty(polyglue_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline polyglue_status polyglue_provider_check(polyglue_token owner) {
    return polyglue_provider_is_empty(owner) ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
}

static inline void polyglue_provider_clear(polyglue_token* owner) {
    if (!polyglue_provider_is_empty(*owner)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_provider_release(*owner);
        *owner = empty;
    }
}

static inline void polyglue_weak_clear(polyglue_token* weak) {
    if (!polyglue_provider_is_empty(*weak)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_weak_release(*weak);
        *weak = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
