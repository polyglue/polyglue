#ifndef CONFORMANCE_PAIRS_C_OBJECTS_H
#define CONFORMANCE_PAIRS_C_OBJECTS_H

#include <polyglue/value.h>
#include <stdint.h>

#include "c-thread.h"

/* A counter that C implements. It lives until its last reference is released. */
typedef struct c_counter {
    char label[16];
    char owner[16];
    int32_t total;
} c_counter;

/* A step that C implements. It adds the amount to its argument and remembers how it was called. */
typedef struct c_step {
    int32_t amount;
    int32_t calls;
    c_thread_id thread;
} c_step;

/* Each function creates one object. The caller owns the reference and may read the state while it holds it. */
polyglue_status c_counter_create(polyglue_bytes_view label, int32_t start, polyglue_token* owner, c_counter** state);
polyglue_status c_named_create(polyglue_bytes_view label, polyglue_bytes_view name, polyglue_token* owner, c_counter** state);
polyglue_status c_step_create(int32_t amount, polyglue_token* owner, c_step** state);

#endif
