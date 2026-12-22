#ifndef POLYGLUE_EXECUTOR_H
#define POLYGLUE_EXECUTOR_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_MAX_EXECUTOR_NAME_BYTES UINT64_C(64)

/* How calls enter the providers of an attachment. OWNER_THREAD admits a call only on the owner executor's thread. ANY_THREAD admits it on any thread, because those providers reach their owner thread themselves. */
typedef uint32_t polyglue_entry;
#define POLYGLUE_ENTRY_OWNER_THREAD UINT32_C(0)
#define POLYGLUE_ENTRY_ANY_THREAD UINT32_C(1)

typedef struct polyglue_task {
    void* data;
    void(POLYGLUE_CALL* run)(void* data);
    void(POLYGLUE_CALL* abandon)(void* data);
} polyglue_task;

typedef struct polyglue_executor {
    polyglue_abi_header header;
    void* cookie;
    uint8_t(POLYGLUE_CALL* isCurrent)(void* cookie);
    polyglue_status(POLYGLUE_CALL* submit)(void* cookie, polyglue_task task);
    void(POLYGLUE_CALL* destroy)(void* cookie);
} polyglue_executor;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_attach(polyglue_token scope, const polyglue_executor* owner, polyglue_entry entry, polyglue_token* attachment, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_bind_executor(polyglue_token attachment, polyglue_bytes_view name, const polyglue_executor* executor, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_is_current(polyglue_token attachment, polyglue_bytes_view name, uint8_t* current, polyglue_error_details** details);
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_attachment_submit(polyglue_token attachment, polyglue_bytes_view name, polyglue_task task, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Task = polyglue_task;
using Executor = polyglue_executor;
using Entry = polyglue_entry;
inline constexpr auto entryOwnerThread = POLYGLUE_ENTRY_OWNER_THREAD;
inline constexpr auto entryAnyThread = POLYGLUE_ENTRY_ANY_THREAD;
inline constexpr auto maxExecutorNameBytes = POLYGLUE_MAX_EXECUTOR_NAME_BYTES;

}  // namespace polyglue::abi
#endif

#endif
