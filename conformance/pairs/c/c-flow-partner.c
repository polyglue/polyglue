#include <pairs/flow-partner.h>
#include <pairs/page-buyer.h>
#include <pairs/step.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <stdlib.h>

#include "c-async.h"
#include "c-host.h"
#include "c-model-rules.h"
#include "c-objects.h"

/* An operation that ends after the call that started it. Its step lives until that end. */
typedef struct c_pending {
    polyglue_completion completion;
    pairs_step_ref step;
    int32_t value;
} c_pending;

/* The state of this partner, which the threads of every caller share. */
static c_lock lock = C_LOCK_INIT;
static c_pending waiting;
static int has_waiting = 0;
static int permits = 0;
static polyglue_completion endless_run;
static int running = 0;
static int streaming = 0;
static int32_t produced = 0;

typedef const polyglue_bytes_view* c_note;

/* Defines an async operation that answers with the rule of its type. */
#define C_ANSWER(name, type)                                                                                                           \
    static polyglue_status answer_##name(void* cookie, type value, polyglue_completion completion, polyglue_error_details** details) { \
        (void)cookie;                                                                                                                  \
        (void)details;                                                                                                                 \
        c_arena arena = {NULL};                                                                                                        \
        const type next = c_next_##name(&arena, value);                                                                                \
        const polyglue_status status = c_async_finish(completion, &next, sizeof(next));                                                \
        c_arena_clear(&arena);                                                                                                         \
        return status;                                                                                                                 \
    }

C_ANSWER(names, polyglue_list)
C_ANSWER(page, pairs_page_buyer)
C_ANSWER(note, c_note)
C_ANSWER(outcome, polyglue_result)

static polyglue_status answer_count(void* cookie, int32_t value, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const int32_t next = value + 1;
    return c_async_finish(completion, &next, sizeof(next));
}

/* Answers with a new object and releases the reference of this host, because the result keeps its own. */
static polyglue_status answer_owner(polyglue_status status, polyglue_token owner, polyglue_completion completion) {
    if (status != POLYGLUE_OK) {
        return status;
    }

    status = c_async_finish(completion, &owner, sizeof(owner));
    polyglue_provider_release(owner, NULL);
    return status;
}

static polyglue_status answer_counter(void* cookie, polyglue_bytes_view label, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    pairs_counter_ref counter = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_counter_create(label, 0, &counter, NULL);
    return answer_owner(status, counter, completion);
}

static polyglue_status answer_step(void* cookie, int32_t amount, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    pairs_step_ref step = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_step_create(amount, &step, NULL);
    return answer_owner(status, step, completion);
}

static polyglue_status answer_nothing(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return c_async_finish(completion, NULL, 0);
}

static void call_on_thread(void* argument) {
    const c_pending pending = *(const c_pending*)argument;
    int32_t answer = 0;
    const polyglue_status status = pairs_step_call(pending.step, pending.value, &answer, NULL);
    free(argument);

    if (status == POLYGLUE_OK) {
        c_async_finish(pending.completion, &answer, sizeof(answer));
        return;
    }

    (void)polyglue_async_fail(pending.completion, status, polyglue_text("The step failed on another thread"), NULL);
    polyglue_async_end(pending.completion, NULL);
}

static polyglue_status call_from_thread(void* cookie, pairs_step_ref step, int32_t value, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_pending* const pending = (c_pending*)malloc(sizeof(*pending));

    if (!pending) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *pending = (c_pending){completion, step, value};

    if (!c_thread_start(call_on_thread, pending)) {
        free(pending);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return POLYGLUE_OK;
}

static polyglue_status answer_at_once(void* cookie, int32_t value, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return c_async_finish(completion, &value, sizeof(value));
}

static polyglue_status answer_when_open(void* cookie, int32_t value, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_open = permits > 0;

    if (is_open) {
        --permits;
    } else {
        waiting.completion = completion;
        waiting.value = value;
        has_waiting = 1;
    }

    c_lock_leave(&lock);
    return is_open ? c_async_finish(completion, &value, sizeof(value)) : POLYGLUE_OK;
}

static polyglue_status open_gate(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_waiting = has_waiting;
    const c_pending pending = waiting;
    has_waiting = 0;
    permits += is_waiting ? 0 : 1;
    c_lock_leave(&lock);
    return is_waiting ? c_async_finish(pending.completion, &pending.value, sizeof(pending.value)) : POLYGLUE_OK;
}

static polyglue_status fail_later(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    (void)polyglue_async_fail(completion, POLYGLUE_PROVIDER_FAILED, polyglue_text("The operation fails after it started"), NULL);
    return polyglue_async_end(completion, NULL);
}

static polyglue_status run_endlessly(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    endless_run = completion;
    running = 1;
    c_lock_leave(&lock);
    return POLYGLUE_OK;
}

/* The answer is given outside the lock, because it can run code of the caller. */
static polyglue_status stop(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    static const int32_t answer = 0;
    c_lock_enter(&lock);
    const int is_running_now = running;
    const polyglue_completion ended = endless_run;
    running = 0;
    c_lock_leave(&lock);
    return is_running_now ? c_async_finish(ended, &answer, sizeof(answer)) : POLYGLUE_OK;
}

/* Submits a flag that the threads of every caller share. */
static polyglue_status submit_flag(const int* flag, polyglue_reply* reply, polyglue_error_details** details) {
    c_lock_enter(&lock);
    const uint8_t value = *flag != 0;
    c_lock_leave(&lock);
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status is_running(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_flag(&running, reply, details);
}

/* A stream that offers a number whenever the reader asks for one. It needs no thread, because the reader's request wakes it. */
typedef struct c_stream {
    polyglue_token producer;
    int32_t next;
    int32_t count;
    int endless;
    polyglue_status end;
} c_stream;

/* Hands over numbers until the reader has enough, then waits for its next request. The stream frees itself when it ends. */
static void pump(void* data) {
    c_stream* const stream = (c_stream*)data;
    polyglue_status status = POLYGLUE_OK;

    while (status == POLYGLUE_OK && (stream->endless || stream->next < stream->count)) {
        status = polyglue_stream_offer(stream->producer, &stream->next, sizeof(stream->next), NULL);

        if (status == POLYGLUE_OK) {
            ++stream->next;

            if (stream->endless) {
                c_lock_enter(&lock);
                ++produced;
                c_lock_leave(&lock);
            }
        }
    }

    if (status == POLYGLUE_NOT_READY) {
        polyglue_notification notification = {stream, pump, NULL};

        if (polyglue_stream_producer_watch(stream->producer, &notification, NULL) == POLYGLUE_OK) {
            return;
        }
    }

    if (status == POLYGLUE_OK) {
        polyglue_stream_end(stream->producer, stream->end, NULL);
    }

    if (stream->endless) {
        c_lock_enter(&lock);
        streaming = 0;
        c_lock_leave(&lock);
    }

    polyglue_stream_release(stream->producer, NULL);
    free(stream);
}

static polyglue_status open_stream(int32_t count, int endless, polyglue_status end, polyglue_reply* reply, polyglue_error_details** details) {
    c_stream* const stream = (c_stream*)calloc(1, sizeof(*stream));

    if (!stream) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stream->count = count;
    stream->endless = endless;
    stream->end = end;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &stream->producer, &source, NULL);
    }

    if (status != POLYGLUE_OK) {
        free(stream);
        return status;
    }

    status = polyglue_submit(reply, &source, sizeof(source), details);
    pump(stream);
    return status;
}

static polyglue_status stream_numbers(void* cookie, int32_t count, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return open_stream(count, 0, POLYGLUE_OK, reply, details);
}

static polyglue_status stream_endlessly(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    c_lock_enter(&lock);
    streaming = 1;
    produced = 0;
    c_lock_leave(&lock);
    return open_stream(0, 1, POLYGLUE_OK, reply, details);
}

static polyglue_status stream_and_fail(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return open_stream(2, 0, POLYGLUE_PROVIDER_FAILED, reply, details);
}

static polyglue_status is_streaming(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_flag(&streaming, reply, details);
}

static polyglue_status produced_count(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    c_lock_enter(&lock);
    const int32_t count = produced;
    c_lock_leave(&lock);
    return polyglue_submit(reply, &count, sizeof(count), details);
}

polyglue_status c_host_flow_partner(polyglue_token* partner) {
    static const pairs_flow_partner_table table = {
        answer_count,
        answer_names,
        answer_page,
        answer_note,
        answer_outcome,
        answer_counter,
        answer_step,
        answer_nothing,
        call_from_thread,
        answer_at_once,
        answer_when_open,
        open_gate,
        fail_later,
        run_endlessly,
        stop,
        is_running,
        stream_numbers,
        stream_endlessly,
        is_streaming,
        produced_count,
        stream_and_fail,
    };
    return pairs_flow_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
