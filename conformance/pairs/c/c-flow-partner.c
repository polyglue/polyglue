#include <polyglue/cancellation.h>
#include <stdlib.h>
#include <string.h>

#include "c-host.h"
#include "c-model-rules.h"
#include "c-objects.h"

/* An operation that ends after the call that started it. */
typedef struct c_pending {
    polyglue_token completion;
    polyglue_token execution;
    polyglue_token step;
    int32_t value;
} c_pending;

/* The state of this partner, which the threads of every caller share. */
static c_lock lock = C_LOCK_INIT;
static c_pending waiting;
static int has_waiting = 0;
static int permits = 0;
static int running = 0;
static polyglue_token observer;
static int observing = 0;
static int streaming = 0;
static int32_t produced = 0;

/* Ends the work of an operation and releases its two handles. */
static polyglue_status finish(polyglue_token completion, polyglue_token execution, polyglue_status status) {
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return status;
}

/* Defines an async operation that answers with the rule of its type. */
#define C_ANSWER(name, type)                                                                                                            \
    static polyglue_status POLYGLUE_CALL answer_##name(void* cookie, polyglue_token completion, polyglue_token execution, type value) { \
        (void)cookie;                                                                                                                   \
        c_arena arena = {NULL};                                                                                                         \
        const polyglue_status status = pairs_flow_partner_answer_##name##_complete(completion, c_next_##name(&arena, value));           \
        c_arena_clear(&arena);                                                                                                          \
        return finish(completion, execution, status);                                                                                   \
    }

C_ANSWER(names, pairs_list_string)
C_ANSWER(page, pairs_page_buyer)
C_ANSWER(note, pairs_optional_string)
C_ANSWER(outcome, pairs_result_6_string_level)

static polyglue_status POLYGLUE_CALL answer_count(void* cookie, polyglue_token completion, polyglue_token execution, int32_t value) {
    (void)cookie;
    return finish(completion, execution, pairs_flow_partner_answer_count_complete(completion, value + 1));
}

static polyglue_status POLYGLUE_CALL answer_counter(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view label) {
    (void)cookie;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = c_counter_create(label, 0, &owner, NULL);

    if (status == POLYGLUE_OK) {
        status = pairs_flow_partner_answer_counter_complete(completion, owner);
        polyglue_provider_release(owner, NULL);
    }

    return finish(completion, execution, status);
}

static polyglue_status POLYGLUE_CALL answer_step(void* cookie, polyglue_token completion, polyglue_token execution, int32_t amount) {
    (void)cookie;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = c_step_create(amount, &owner, NULL);

    if (status == POLYGLUE_OK) {
        status = pairs_flow_partner_answer_step_complete(completion, owner);
        polyglue_provider_release(owner, NULL);
    }

    return finish(completion, execution, status);
}

static polyglue_status POLYGLUE_CALL answer_nothing(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    return finish(completion, execution, pairs_flow_partner_answer_nothing_complete(completion));
}

/* The operation keeps the step until its execution ends, so the thread calls it before that. */
static void invoke_on_thread(void* argument) {
    c_pending* const pending = (c_pending*)argument;
    int32_t answer = 0;
    const polyglue_status status = pairs_step_invoke(pending->step, pending->value, &answer, NULL);

    if (status == POLYGLUE_OK) {
        pairs_flow_partner_call_from_thread_complete(pending->completion, answer);
    } else {
        pairs_flow_partner_call_from_thread_fail(pending->completion, status);
    }

    finish(pending->completion, pending->execution, status);
    free(pending);
}

static polyglue_status POLYGLUE_CALL call_from_thread(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token step, int32_t value) {
    (void)cookie;
    c_pending* const pending = (c_pending*)calloc(1, sizeof(*pending));

    if (!pending) {
        return finish(completion, execution, POLYGLUE_RESOURCE_EXHAUSTED);
    }

    pending->completion = completion;
    pending->execution = execution;
    pending->step = step;
    pending->value = value;

    if (!c_thread_start(invoke_on_thread, pending)) {
        free(pending);
        return finish(completion, execution, POLYGLUE_RESOURCE_EXHAUSTED);
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL answer_at_once(void* cookie, polyglue_token completion, polyglue_token execution, int32_t value) {
    (void)cookie;
    return finish(completion, execution, pairs_flow_partner_answer_at_once_complete(completion, value));
}

static polyglue_status POLYGLUE_CALL answer_when_open(void* cookie, polyglue_token completion, polyglue_token execution, int32_t value) {
    (void)cookie;
    c_lock_enter(&lock);
    const int is_open = permits > 0;

    if (is_open) {
        --permits;
    } else {
        waiting.completion = completion;
        waiting.execution = execution;
        waiting.value = value;
        has_waiting = 1;
    }

    c_lock_leave(&lock);
    return is_open ? finish(completion, execution, pairs_flow_partner_answer_when_open_complete(completion, value)) : POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL open_gate(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_waiting = has_waiting;
    const c_pending pending = waiting;
    has_waiting = 0;
    permits += is_waiting ? 0 : 1;
    c_lock_leave(&lock);
    return is_waiting ? finish(pending.completion, pending.execution, pairs_flow_partner_answer_when_open_complete(pending.completion, pending.value)) : POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL fail_later(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    return finish(completion, execution, pairs_flow_partner_fail_fail(completion, POLYGLUE_PROVIDER_FAILED));
}

/* The caller cancelled the token, so the endless work ends here. */
static void POLYGLUE_CALL stop_running(void* data) {
    c_pending* const pending = (c_pending*)data;
    pairs_flow_partner_run_endlessly_fail(pending->completion, POLYGLUE_CANCELLED);
    finish(pending->completion, pending->execution, POLYGLUE_OK);
    c_lock_enter(&lock);
    running = 0;
    c_lock_leave(&lock);
}

static polyglue_status POLYGLUE_CALL run_endlessly(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token token) {
    (void)cookie;
    c_pending* const pending = (c_pending*)calloc(1, sizeof(*pending));

    if (!pending) {
        return finish(completion, execution, POLYGLUE_RESOURCE_EXHAUSTED);
    }

    pending->completion = completion;
    pending->execution = execution;
    c_lock_enter(&lock);
    running = 1;
    c_lock_leave(&lock);
    polyglue_notification notification = {pending, stop_running, free};
    polyglue_token subscribed = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_cancel_token_subscribe(token, &notification, &subscribed, NULL);

    if (status != POLYGLUE_OK) {
        c_lock_enter(&lock);
        running = 0;
        c_lock_leave(&lock);
        free(pending);
        return finish(completion, execution, status);
    }

    c_lock_enter(&lock);
    observer = subscribed;
    observing = 1;
    c_lock_leave(&lock);
    return POLYGLUE_OK;
}

/* The work has ended when its observer can be released, which no observer can do inside its own notification. */
static polyglue_status POLYGLUE_CALL is_running(void* cookie, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);

    if (!running && observing && polyglue_cancel_observer_release(observer, NULL) == POLYGLUE_OK) {
        observing = 0;
    }

    *result = (uint8_t)(running || observing);
    c_lock_leave(&lock);
    return POLYGLUE_OK;
}

/* A stream that offers a number whenever the reader asks for one. It needs no thread, because the reader's request wakes it. */
typedef struct c_stream {
    polyglue_token producer;
    int32_t next;
    int32_t count;
    int endless;
    polyglue_status end;
} c_stream;

static void POLYGLUE_CALL keep_stream(void* data) {
    (void)data;
}

/* Hands over numbers until the reader has enough, then waits for its next request. The stream frees itself when it ends. */
static void POLYGLUE_CALL pump(void* data) {
    c_stream* const stream = (c_stream*)data;
    polyglue_status status = POLYGLUE_OK;

    while (status == POLYGLUE_OK && (stream->endless || stream->next < stream->count)) {
        status = pairs_stream_int32_offer(stream->producer, stream->next);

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
        polyglue_notification notification = {stream, pump, keep_stream};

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

static polyglue_status open_stream(int32_t count, int endless, polyglue_status end, polyglue_status(POLYGLUE_CALL* submit)(void*, polyglue_token), void* resultCookie) {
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

    status = submit(resultCookie, source);
    pump(stream);
    return status;
}

static polyglue_status POLYGLUE_CALL stream_numbers(void* cookie, int32_t count, pairs_flow_partner_stream_numbers_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return open_stream(count, 0, POLYGLUE_OK, submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL stream_endlessly(void* cookie, pairs_flow_partner_stream_endlessly_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    streaming = 1;
    produced = 0;
    c_lock_leave(&lock);
    return open_stream(0, 1, POLYGLUE_OK, submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL stream_and_fail(void* cookie, pairs_flow_partner_stream_and_fail_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return open_stream(2, 0, POLYGLUE_PROVIDER_FAILED, submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL is_streaming(void* cookie, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    *result = (uint8_t)streaming;
    c_lock_leave(&lock);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL produced_count(void* cookie, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    *result = produced;
    c_lock_leave(&lock);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_flow_partner(polyglue_token* partner) {
    static const pairs_flow_partner_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(pairs_flow_partner_table)},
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
        is_running,
        stream_numbers,
        stream_endlessly,
        is_streaming,
        produced_count,
        stream_and_fail,
    };
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_flow_partner_bind(context, &table, NULL, destroy, partner) : status;
}
