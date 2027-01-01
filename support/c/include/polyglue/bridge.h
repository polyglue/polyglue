#ifndef POLYGLUE_BRIDGE_H
#define POLYGLUE_BRIDGE_H

/* The functions of the runtime that the bridge of a module calls. An app calls the ones of the other headers. */

#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How the values of one type cross between C and the C++ values the runtime keeps. The contract names the type, so a value never reaches a reader that expects another one. */
typedef struct polyglue_value_type {
    polyglue_contract_id contract;
    /* The size of the C value, which is 0 for a type without a value. */
    uint32_t size;
    /* 1 when the C value borrows from memory that an owner keeps. */
    uint32_t borrows;
    /* Checks a borrowed C value and copies it. */
    polyglue_status(POLYGLUE_CALL* read)(const void* view, polyglue_payload* value, polyglue_error_details** details);
    /* Writes the C value of a C++ value, which moves into the memory when the C value borrows from it. */
    polyglue_status(POLYGLUE_CALL* view)(void* value, void* view, polyglue_payload* memory, polyglue_error_details** details);
} polyglue_value_type;

/* Where a table function submits its result. */
struct polyglue_reply {
    const polyglue_value_type* type;
    polyglue_payload value;
};

/* Locks the object a weak reference names: it writes a new owner and sets present to 1, or sets it to 0 once the object has gone. */
typedef polyglue_status(POLYGLUE_CALL* polyglue_weak_lock)(void* object, polyglue_token* owner, uint32_t* present);

/* A weak reference to an object that lives on its own, whose lock runs outside every runtime lock. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_weak_create(polyglue_token scope, polyglue_payload* object, polyglue_weak_lock lock, polyglue_token* weak, polyglue_error_details** details);

/* The side of an operation or a stream that takes its values, and the one that gives them. */
#define POLYGLUE_VALUE_READER 1u
#define POLYGLUE_VALUE_WRITER 2u

/* Tells an operation, a completion or a stream how its value crosses on one side, before its token leaves C++. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_value_bind(polyglue_token token, uint32_t side, const polyglue_value_type* type, polyglue_error_details** details);

typedef struct polyglue_async_invocation {
    polyglue_token completion;
    polyglue_token execution;
    const polyglue_abi_header* table;
    void* cookie;
    const void* arguments;
} polyglue_async_invocation;

typedef polyglue_status(POLYGLUE_CALL* polyglue_async_entry)(const polyglue_async_invocation* invocation);

/* A claimed delivery. On success data points to the result. On failure data is NULL, or points to the polyglue_error_details the provider published with polyglue_async_settle_failure, which stay valid until the delivery is released. */
typedef struct polyglue_async_delivery {
    polyglue_token owner;
    polyglue_status status;
    const void* data;
} polyglue_async_delivery;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_payload* arguments, polyglue_token* prepared, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_settle(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_payload* payload, polyglue_error_details** details);
/* Fails an operation with owned error details whose code is the failure status. The call takes the details in every case, including when it fails. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_settle_failure(polyglue_token completion, polyglue_contract_id operationContract, polyglue_error_details* failure, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, uint8_t* cancelled, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_watch(polyglue_token execution, polyglue_notification* notification, polyglue_error_details** details);
/* Keeps memory that the implementation borrows until its work ends. */
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_keep(polyglue_token execution, polyglue_payload* memory, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution, polyglue_error_details** details);

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery* delivery, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery, polyglue_error_details** details);

#define POLYGLUE_STREAM_ITEM 1u
#define POLYGLUE_STREAM_END 2u

typedef struct polyglue_stream_event {
    uint32_t kind;
    polyglue_status status;
    polyglue_payload item;
} polyglue_stream_event;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_pull(polyglue_token subscription, polyglue_stream_event* event, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_stream_push(polyglue_token producer, polyglue_payload* item, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using ValueType = polyglue_value_type;
using WeakLock = polyglue_weak_lock;
using AsyncInvocation = polyglue_async_invocation;
using AsyncDelivery = polyglue_async_delivery;
using AsyncEntry = polyglue_async_entry;
using StreamEvent = polyglue_stream_event;
inline constexpr auto valueReader = POLYGLUE_VALUE_READER;
inline constexpr auto valueWriter = POLYGLUE_VALUE_WRITER;
inline constexpr auto streamItem = POLYGLUE_STREAM_ITEM;
inline constexpr auto streamEnd = POLYGLUE_STREAM_END;

}  // namespace polyglue::abi
#endif

#endif
