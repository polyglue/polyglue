#ifndef POLYGLUE_EXECUTOR_H
#define POLYGLUE_EXECUTOR_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How calls enter the providers of an attachment. OWNER_THREAD admits a call only on the owner executor's thread. ANY_THREAD admits it on any thread, because those providers reach their owner thread themselves. */
typedef uint32_t polyglue_entry;
#define POLYGLUE_ENTRY_OWNER_THREAD 0u
#define POLYGLUE_ENTRY_ANY_THREAD 1u

typedef struct polyglue_executor {
    polyglue_abi_header header;
    void* cookie;
    uint8_t(POLYGLUE_CALL* isCurrent)(void* cookie);
    void(POLYGLUE_CALL* destroy)(void* cookie);
} polyglue_executor;

POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_context_attach(polyglue_token scope, const polyglue_executor* owner, polyglue_entry entry, polyglue_token* attachment, polyglue_error_details** details);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Executor = polyglue_executor;
using Entry = polyglue_entry;
inline constexpr auto entryOwnerThread = POLYGLUE_ENTRY_OWNER_THREAD;
inline constexpr auto entryAnyThread = POLYGLUE_ENTRY_ANY_THREAD;

}  // namespace polyglue::abi
#endif

#endif
