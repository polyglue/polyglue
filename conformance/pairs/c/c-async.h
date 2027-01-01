#ifndef CONFORMANCE_PAIRS_C_ASYNC_H
#define CONFORMANCE_PAIRS_C_ASYNC_H

#include <polyglue/async.h>

#include "c-thread.h"

/* Takes the result of an operation as soon as it has one, and releases the operation. The partner has ten seconds. */
static inline polyglue_status c_async_await(polyglue_token* operation, void* result, uint64_t size, polyglue_token* owner) {
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_async_take(*operation, result, size, owner, NULL);

    for (int patience = 10000; patience > 0 && status == POLYGLUE_NOT_READY; --patience) {
        c_thread_pause();
        status = polyglue_async_take(*operation, result, size, owner, NULL);
    }

    polyglue_async_operation_release(*operation, NULL);
    *operation = empty;
    return status;
}

/* Answers a call and ends its work. A caller that cancelled its call no longer takes the answer. */
static inline polyglue_status c_async_finish(polyglue_completion completion, const void* result, uint64_t size) {
    (void)polyglue_async_complete(completion, result, size, NULL);
    return polyglue_async_end(completion, NULL);
}

#endif
