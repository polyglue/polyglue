#ifndef POLYGLUE_ABI_H
#define POLYGLUE_ABI_H

#include <stddef.h>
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

#define POLYGLUE_ABI_VERSION 3u

/* The status of every call. C and C++ share this fixed-width type, so a function has the same type in both languages, even when one calls the other through a pointer. */
typedef uint32_t polyglue_status;

#ifdef __cplusplus
}

namespace polyglue {

// The status of every C ABI call. Its enumerators live in this struct, so C++ writes Status::Ok without adding them to the namespace, and each converts to the uint32_t status that C and C++ share at the ABI.
struct StatusValues {
    enum Status : uint32_t {
        Ok = 0,
        InvalidArgument = 1,
        InvalidDescriptor = 2,
        InvalidOrigin = 3,
        StaleHandle = 4,
        WrongHandleKind = 5,
        IncompatibleContract = 6,
        IncompatibleAbi = 7,
        ClosedContext = 8,
        InvalidState = 9,
        ResourceExhausted = 10,
        DrainPending = 11,
        InternalError = 12,
        ProviderFailed = 13,
        Cancelled = 14,
        HostLost = 15,
        NotReady = 16,
        SchedulerRejected = 17,
        ClosedAttachment = 18,
        MissingService = 19,
        MissingStaticBinding = 20,
        DuplicateStaticBinding = 21,
        UnsupportedCapability = 22,
        UnavailablePlatform = 23,
        WrongExecutor = 24,
        UnsupportedSync = 25,
        ReentrantWait = 26,
        ConversionFailed = 27,
        PrecisionLoss = 28,
        DeadlineExceeded = 29,
        MissingBinary = 30,
    };
};

using Status = StatusValues::Status;

}  // namespace polyglue

#define POLYGLUE_OK polyglue::Status::Ok
#define POLYGLUE_INVALID_ARGUMENT polyglue::Status::InvalidArgument
#define POLYGLUE_INVALID_DESCRIPTOR polyglue::Status::InvalidDescriptor
#define POLYGLUE_INVALID_ORIGIN polyglue::Status::InvalidOrigin
#define POLYGLUE_STALE_HANDLE polyglue::Status::StaleHandle
#define POLYGLUE_WRONG_HANDLE_KIND polyglue::Status::WrongHandleKind
#define POLYGLUE_INCOMPATIBLE_CONTRACT polyglue::Status::IncompatibleContract
#define POLYGLUE_INCOMPATIBLE_ABI polyglue::Status::IncompatibleAbi
#define POLYGLUE_CLOSED_CONTEXT polyglue::Status::ClosedContext
#define POLYGLUE_INVALID_STATE polyglue::Status::InvalidState
#define POLYGLUE_RESOURCE_EXHAUSTED polyglue::Status::ResourceExhausted
#define POLYGLUE_DRAIN_PENDING polyglue::Status::DrainPending
#define POLYGLUE_INTERNAL_ERROR polyglue::Status::InternalError
#define POLYGLUE_PROVIDER_FAILED polyglue::Status::ProviderFailed
#define POLYGLUE_CANCELLED polyglue::Status::Cancelled
#define POLYGLUE_HOST_LOST polyglue::Status::HostLost
#define POLYGLUE_NOT_READY polyglue::Status::NotReady
#define POLYGLUE_SCHEDULER_REJECTED polyglue::Status::SchedulerRejected
#define POLYGLUE_CLOSED_ATTACHMENT polyglue::Status::ClosedAttachment
#define POLYGLUE_MISSING_SERVICE polyglue::Status::MissingService
#define POLYGLUE_MISSING_STATIC_BINDING polyglue::Status::MissingStaticBinding
#define POLYGLUE_DUPLICATE_STATIC_BINDING polyglue::Status::DuplicateStaticBinding
#define POLYGLUE_UNSUPPORTED_CAPABILITY polyglue::Status::UnsupportedCapability
#define POLYGLUE_UNAVAILABLE_PLATFORM polyglue::Status::UnavailablePlatform
#define POLYGLUE_WRONG_EXECUTOR polyglue::Status::WrongExecutor
#define POLYGLUE_UNSUPPORTED_SYNC polyglue::Status::UnsupportedSync
#define POLYGLUE_REENTRANT_WAIT polyglue::Status::ReentrantWait
#define POLYGLUE_CONVERSION_FAILED polyglue::Status::ConversionFailed
#define POLYGLUE_PRECISION_LOSS polyglue::Status::PrecisionLoss
#define POLYGLUE_DEADLINE_EXCEEDED polyglue::Status::DeadlineExceeded
#define POLYGLUE_MISSING_BINARY polyglue::Status::MissingBinary
#define POLYGLUE_STATUS_LAST polyglue::Status::MissingBinary

extern "C" {
#else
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
#endif

#define POLYGLUE_LEASE_SCOPED 0u
#define POLYGLUE_LEASE_ONE_SHOT 1u

typedef struct polyglue_abi_header {
    uint32_t abiVersion;
    uint32_t structSize;
} polyglue_abi_header;

/* Owned details of a failed call. polyglue/error-details.h declares the functions that read and destroy them. */
typedef struct polyglue_error_details polyglue_error_details;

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

// The first eight limits bound the live objects of one kind in the context, and the others bound bytes, accesses and roots. A creation beyond a limit fails with POLYGLUE_RESOURCE_EXHAUSTED.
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
    /* The bytes of the buffers that DataRef owners share, where a slice adds nothing. */
    polyglue_limit ownedBytes;
    /* The bytes of the live value buffers, which carry text, bytes and lists between languages. */
    polyglue_limit temporaryBytes;
    /* The calls in progress, the leases and the reads and writes of shared buffers. */
    polyglue_limit accessLeases;
    /* The implementations that one attachment keeps alive. */
    polyglue_limit attachmentRoots;
    /* The bytes of the arguments of the async operations that one attachment has not finished. */
    polyglue_limit attachmentQueuedBytes;
    /* The bytes of the items that wait in one stream. An offer that must wait for space returns POLYGLUE_NOT_READY, and only an item larger than the limit fails. */
    polyglue_limit streamQueuedBytes;
    /* 1 records the context's transitions in its bounded trace log, and 0, the default, records nothing. */
    uint32_t traceEnabled;
    uint32_t reserved;
} polyglue_context_options;

// The live objects of each kind in a context, so a conformance check can prove that every kind returns to its baseline. The caller sets the header and the core fills every count.
typedef struct polyglue_context_counts {
    polyglue_abi_header header;
    uint64_t providers;
    uint64_t operations;
    uint64_t cancellations;
    uint64_t values;
    uint64_t references;
    uint64_t attachments;
    uint64_t streams;
    uint64_t data;
    /* The bytes in use of each budget, and the accesses in progress. The queued bytes add up every attachment and stream. */
    uint64_t ownedBytes;
    uint64_t temporaryBytes;
    uint64_t queuedBytes;
    uint64_t accessLeases;
} polyglue_context_counts;

/* The transitions a context traces. Each event names the runtime-generated IDs of its context, attachment and async operation, never a handle, value or pointer. */
typedef uint32_t polyglue_trace_transition;
#define POLYGLUE_TRACE_CONTEXT_OPENED 1u
#define POLYGLUE_TRACE_CONTEXT_CLOSING 2u
#define POLYGLUE_TRACE_ATTACHMENT_OPENED 3u
#define POLYGLUE_TRACE_ATTACHMENT_CLOSING 4u
#define POLYGLUE_TRACE_PROVIDER_CREATED 5u
#define POLYGLUE_TRACE_OPERATION_STARTED 6u
#define POLYGLUE_TRACE_OPERATION_CANCELLING 7u
#define POLYGLUE_TRACE_OPERATION_COMPLETED 8u

/* One traced transition. An ID is 0 when the transition has no attachment or operation, the status is the outcome a completion publishes, and the time is monotonic nanoseconds since the context opened. */
typedef struct polyglue_trace_event {
    uint64_t context;
    uint64_t attachment;
    uint64_t operation;
    uint64_t elapsedNanoseconds;
    polyglue_trace_transition transition;
    polyglue_status status;
} polyglue_trace_event;

POLYGLUE_API const char* POLYGLUE_CALL polyglue_status_name(polyglue_status status);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_open(const polyglue_context_options* options, polyglue_token* control, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeoutMilliseconds, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_counts_read(polyglue_token control, polyglue_context_counts* counts, polyglue_error_details** details);
/* Moves up to capacity of the oldest traced events into events, in the order they happened, and reports the events the full or busy log could not keep since the last read. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_trace_read(polyglue_token control, polyglue_trace_event* events, uint32_t capacity, uint32_t* count, uint64_t* dropped, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeoutMilliseconds, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment, polyglue_error_details** details);

/* A host holds each ticket it keeps: a provider owner, a service reference, a lease, a weak reference, a stream source or a subscription. Once the attachment closes, every use of a held ticket fails with POLYGLUE_CLOSED_ATTACHMENT before it reaches a provider, and only its release and the cancel of a subscription still work. A ticket has one holder, so another attachment gets POLYGLUE_INVALID_ORIGIN, except for a stream source, which moves to the attachment that holds it last. A retained ticket starts without a holder, so it can go to another host. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_hold(polyglue_token attachment, polyglue_token ticket, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease, polyglue_error_details** details);
/* A weak reference names a provider without keeping it alive. Weakening a service reference names the implementation its slot holds at that moment, and an empty slot fails like a call through it. An upgrade sets present to 1 and returns a new owner, or sets it to 0 once every owner has gone. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_weaken(polyglue_token owner, polyglue_token* weak, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_upgrade(polyglue_token weak, polyglue_token* owner, uint32_t* present, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_retain(polyglue_token weak, polyglue_token* retained, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_release(polyglue_token weak, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease, polyglue_error_details** details);
/* A transfer hands a provider owner to another attachment of the same context. It holds its own owner until the destination claims it once on its executor or its holder abandons it, and closing either attachment or the context revokes it, after which a claim fails and the holder still abandons it. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_transfer_create(polyglue_token owner, polyglue_token destination, polyglue_token* transfer, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_transfer_claim(polyglue_token transfer, polyglue_token destination, polyglue_token* owner, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_transfer_abandon(polyglue_token transfer, polyglue_error_details** details);

/* Admits a call and pins its implementation. When the call reaches the empty slot of a service whose implementation the IDL names, admission creates it first, and a failed creation publishes what happened and what to do into the optional details output. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_error_details** details);

static inline int polyglue_provider_is_empty(polyglue_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline polyglue_status polyglue_provider_check(polyglue_token owner) {
    return polyglue_provider_is_empty(owner) ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
}

static inline void polyglue_provider_clear(polyglue_token* owner) {
    if (!polyglue_provider_is_empty(*owner)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_provider_release(*owner, NULL);
        *owner = empty;
    }
}

static inline void polyglue_weak_clear(polyglue_token* weak) {
    if (!polyglue_provider_is_empty(*weak)) {
        const polyglue_token empty = POLYGLUE_TOKEN_INIT;
        (void)polyglue_weak_release(*weak, NULL);
        *weak = empty;
    }
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Status = polyglue_status;
using AbiHeader = polyglue_abi_header;
using Token = polyglue_token;
using ContractId = polyglue_contract_id;
using ProviderView = polyglue_provider_view;
using ProviderDescriptor = polyglue_provider_descriptor;
using ProviderCall = polyglue_provider_call;
using Limit = polyglue_limit;
using ContextOptions = polyglue_context_options;
using ContextCounts = polyglue_context_counts;
using TraceTransition = polyglue_trace_transition;
using TraceEvent = polyglue_trace_event;
using DestroyProvider = polyglue_destroy_provider;
using ErrorDetails = polyglue_error_details;
inline constexpr auto abiVersion = POLYGLUE_ABI_VERSION;
inline constexpr auto leaseScoped = POLYGLUE_LEASE_SCOPED;
inline constexpr auto leaseOneShot = POLYGLUE_LEASE_ONE_SHOT;
inline constexpr auto providerMaxViews = POLYGLUE_PROVIDER_MAX_VIEWS;
inline constexpr auto traceContextOpened = POLYGLUE_TRACE_CONTEXT_OPENED;
inline constexpr auto traceContextClosing = POLYGLUE_TRACE_CONTEXT_CLOSING;
inline constexpr auto traceAttachmentOpened = POLYGLUE_TRACE_ATTACHMENT_OPENED;
inline constexpr auto traceAttachmentClosing = POLYGLUE_TRACE_ATTACHMENT_CLOSING;
inline constexpr auto traceProviderCreated = POLYGLUE_TRACE_PROVIDER_CREATED;
inline constexpr auto traceOperationStarted = POLYGLUE_TRACE_OPERATION_STARTED;
inline constexpr auto traceOperationCancelling = POLYGLUE_TRACE_OPERATION_CANCELLING;
inline constexpr auto traceOperationCompleted = POLYGLUE_TRACE_OPERATION_COMPLETED;

}  // namespace polyglue::abi
#endif

#endif
