#include <polyglue/cancellation.h>

#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-model-rules.h"
#include "c-objects.h"
#include "c-thread.h"

#define C_PATIENCE 10000

/* Repeats the call until it is ready. The partner has ten seconds. */
#define C_AWAIT(status, call)                                                 \
    do {                                                                      \
        int patience = C_PATIENCE;                                            \
        while (((status) = (call)) == POLYGLUE_NOT_READY && patience-- > 0) { \
            c_thread_pause();                                                 \
        }                                                                     \
    } while (0)

static const char* const c_async_usage = "async";
static const char* const c_stream_usage = "callback-and-stream";
static const char* const c_every_category = "async.async.every-return-category";

/* Releases the operation and empties its handle, because the next call only writes to an empty one. */
static void end_operation(polyglue_token* operation) {
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    polyglue_async_operation_release(*operation, NULL);
    *operation = empty;
}

/* Defines the check of an async operation that answers with the rule of its type. */
#define C_ANSWER_CHECK(name, type, owned_type, clear)                                                        \
    static polyglue_status check_##name(const c_run* run, polyglue_token context, type value) {              \
        c_arena arena = {NULL};                                                                              \
        const type expected = c_next_##name(&arena, value);                                                  \
        polyglue_token operation = POLYGLUE_TOKEN_INIT;                                                      \
        owned_type answer;                                                                                   \
        memset(&answer, 0, sizeof(answer));                                                                  \
        polyglue_status status = pairs_flow_partner_answer_##name(context, run->partner, value, &operation); \
                                                                                                             \
        if (status == POLYGLUE_OK) {                                                                         \
            C_AWAIT(status, pairs_flow_partner_answer_##name##_take(operation, &answer, NULL));              \
            end_operation(&operation);                                                                       \
        }                                                                                                    \
                                                                                                             \
        const int same = status == POLYGLUE_OK && c_same_##name(&answer, expected);                          \
        clear(&answer);                                                                                      \
        c_arena_clear(&arena);                                                                               \
        return same ? POLYGLUE_OK : fail(run, c_every_category, #name, status);                              \
    }

C_ANSWER_CHECK(names, pairs_list_string, polyglue_token, polyglue_value_clear)
C_ANSWER_CHECK(page, pairs_page_buyer, pairs_page_buyer_owned, pairs_page_buyer_owned_clear)
C_ANSWER_CHECK(note, pairs_optional_string, pairs_optional_string_owned, pairs_optional_string_owned_clear)
C_ANSWER_CHECK(outcome, pairs_result_6_string_level, pairs_result_6_string_level_owned, pairs_result_6_string_level_owned_clear)

static polyglue_status verify_values(const c_run* run, polyglue_token context) {
    const polyglue_bytes_view words[] = {polyglue_error_text("a"), polyglue_error_text("b")};
    const pairs_list_string names = {words, C_COUNT(words)};
    const pairs_buyer buyer = {words[0], PAIRS_LEVEL_LOW};
    const pairs_page_buyer page = {{&buyer, 1}, 41};
    C_EXPECT(check_names(run, context, names));
    C_EXPECT(check_page(run, context, page));
    C_EXPECT(check_note(run, context, c_note(NULL)));
    C_EXPECT(check_note(run, context, c_note("found")));
    C_EXPECT(check_outcome(run, context, c_fine()));
    return check_outcome(run, context, c_refused(PAIRS_LEVEL_HIGH));
}

static polyglue_status verify_references(const c_run* run, polyglue_token context) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token counter = POLYGLUE_TOKEN_INIT;
    polyglue_token step = POLYGLUE_TOKEN_INIT;
    int32_t total = 0;
    int32_t answer = 0;
    polyglue_status status = POLYGLUE_OK;
    C_EXPECT(pairs_flow_partner_answer_counter(context, run->partner, polyglue_error_text("late"), &operation));
    C_AWAIT(status, pairs_flow_partner_answer_counter_take(operation, &counter, NULL));
    end_operation(&operation);
    const int counted = status == POLYGLUE_OK && pairs_counter_add(counter, 6, &total, NULL) == POLYGLUE_OK && total == 6;
    polyglue_provider_clear(&counter);

    if (!counted) {
        return fail(run, c_every_category, "counter", status);
    }

    C_EXPECT(pairs_flow_partner_answer_step(context, run->partner, 30, &operation));
    C_AWAIT(status, pairs_flow_partner_answer_step_take(operation, &step, NULL));
    end_operation(&operation);
    const int stepped = status == POLYGLUE_OK && pairs_step_invoke(step, 3, &answer, NULL) == POLYGLUE_OK && answer == 33;
    polyglue_provider_clear(&step);
    return stepped ? POLYGLUE_OK : fail(run, c_every_category, "step", status);
}

static polyglue_status verify_scalars(const c_run* run, polyglue_token context) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    polyglue_status status = POLYGLUE_OK;
    C_EXPECT(pairs_flow_partner_answer_count(context, run->partner, 5, &operation));
    C_AWAIT(status, pairs_flow_partner_answer_count_take(operation, &answer, NULL));
    end_operation(&operation);

    if (status != POLYGLUE_OK || answer != 6) {
        return fail(run, c_every_category, "count", status);
    }

    C_EXPECT(pairs_flow_partner_answer_nothing(context, run->partner, &operation));
    C_AWAIT(status, pairs_flow_partner_answer_nothing_take(operation, NULL));
    end_operation(&operation);

    if (status != POLYGLUE_OK) {
        return fail(run, c_every_category, "nothing", status);
    }

    return passed(run, c_every_category, c_async_usage);
}

/* A page has one thread, so no other one can call the step there. */
#ifndef __EMSCRIPTEN__
static polyglue_status verify_thread(const c_run* run, polyglue_token context) {
    static const char* const id = "callbacks.callback.thread-affinity";
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    c_step* step = NULL;
    int32_t answer = 0;
    C_EXPECT(c_step_create(10, &owner, &step));
    polyglue_status status = pairs_flow_partner_call_from_thread(context, run->partner, owner, 8, &operation);

    if (status == POLYGLUE_OK) {
        C_AWAIT(status, pairs_flow_partner_call_from_thread_take(operation, &answer, NULL));
        end_operation(&operation);
    }

    const int called = status == POLYGLUE_OK && answer == 18 && step->calls == 1 && !c_thread_same(step->thread, c_thread_current());
    polyglue_provider_clear(&owner);
    return called ? passed(run, id, c_stream_usage) : fail(run, id, c_stream_usage, status);
}
#endif

static polyglue_status verify_completion(const c_run* run, polyglue_token context) {
    static const char* const inline_id = "async.async.inline-completion";
    static const char* const delayed_id = "async.async.delayed-completion";
    static const char* const error_id = "async.async.error";
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    polyglue_status status = POLYGLUE_OK;
    C_EXPECT(pairs_flow_partner_answer_at_once(context, run->partner, 7, &operation));
    C_AWAIT(status, pairs_flow_partner_answer_at_once_take(operation, &answer, NULL));
    end_operation(&operation);

    if (status != POLYGLUE_OK || answer != 7) {
        return fail(run, inline_id, c_async_usage, status);
    }

    C_EXPECT(passed(run, inline_id, c_async_usage));
    C_EXPECT(pairs_flow_partner_answer_when_open(context, run->partner, 8, &operation));

    for (int pause = 0; pause < 20; ++pause) {
        c_thread_pause();
    }

    const polyglue_status early = pairs_flow_partner_answer_when_open_take(operation, &answer, NULL);
    const polyglue_status opened = pairs_flow_partner_open(run->partner, NULL);
    C_AWAIT(status, pairs_flow_partner_answer_when_open_take(operation, &answer, NULL));
    end_operation(&operation);

    if (early != POLYGLUE_NOT_READY || opened != POLYGLUE_OK || status != POLYGLUE_OK || answer != 8) {
        return fail(run, delayed_id, c_async_usage, status);
    }

    C_EXPECT(passed(run, delayed_id, c_async_usage));
    C_EXPECT(pairs_flow_partner_fail(context, run->partner, &operation));
    C_AWAIT(status, pairs_flow_partner_fail_take(operation, &answer, NULL));
    end_operation(&operation);
    return status == POLYGLUE_PROVIDER_FAILED ? passed(run, error_id, c_async_usage) : fail(run, error_id, c_async_usage, status);
}

/* Waits until the question has the expected answer. */
static int becomes(const c_run* run, polyglue_status (*question)(polyglue_token, uint8_t*, polyglue_error_details**), uint8_t expected) {
    uint8_t answer = expected ? 0 : 1;

    for (int patience = C_PATIENCE; patience > 0 && question(run->partner, &answer, NULL) == POLYGLUE_OK && answer != expected; --patience) {
        c_thread_pause();
    }

    return answer == expected;
}

/* Runs the endless operation until it is cancelled, through its call and then its token, or through the token alone. */
static int cancels(const c_run* run, polyglue_token context, int through_call) {
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token token = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    polyglue_status status = polyglue_cancel_source_create(context, &source, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_cancel_source_token(source, &token, NULL);
    }

    if (status == POLYGLUE_OK) {
        status = pairs_flow_partner_run_endlessly(context, run->partner, token, &operation);
    }

    const int started = status == POLYGLUE_OK && becomes(run, pairs_flow_partner_is_running, 1);
    const polyglue_status requested = through_call ? polyglue_async_cancel(operation, NULL) : polyglue_cancel_source_request(source, NULL);

    if (started) {
        C_AWAIT(status, pairs_flow_partner_run_endlessly_take(operation, &answer, NULL));
    }

    polyglue_cancel_source_request(source, NULL);
    const int stopped = becomes(run, pairs_flow_partner_is_running, 0);
    end_operation(&operation);
    polyglue_cancel_token_release(token, NULL);
    polyglue_cancel_source_release(source, NULL);
    return started && requested == POLYGLUE_OK && status == POLYGLUE_CANCELLED && stopped;
}

static polyglue_status verify_cancellation(const c_run* run, polyglue_token context) {
    static const char* const id = "async.async.cancellation";
    const int cancelled = cancels(run, context, 1) && cancels(run, context, 0);
    return cancelled ? passed(run, id, c_async_usage) : fail(run, id, c_async_usage, POLYGLUE_OK);
}

/* Subscribes to a source and releases it, because the subscription keeps the stream. */
static polyglue_status subscribe(polyglue_status status, polyglue_token* source, polyglue_token* subscription) {
    if (status == POLYGLUE_OK) {
        status = polyglue_stream_subscribe(*source, subscription, NULL);
    }

    polyglue_stream_clear(source);
    return status;
}

/* Reads one event. An item gives its number, and the end gives its status. */
static int reads(polyglue_token subscription, uint32_t kind, int32_t number, polyglue_status end) {
    pairs_stream_int32_event event;
    memset(&event, 0, sizeof(event));
    polyglue_status status = POLYGLUE_OK;
    C_AWAIT(status, pairs_stream_int32_take(subscription, &event));
    const int same = status == POLYGLUE_OK && event.kind == kind && (kind == POLYGLUE_STREAM_ITEM ? event.value == number : event.status == end);

    if (status == POLYGLUE_OK) {
        pairs_stream_int32_event_clear(&event);
    }

    return same;
}

/* Reads the numbers that arrive before the failure, which drops the ones that were still waiting. */
static int reads_failure(polyglue_token subscription, int32_t limit) {
    if (polyglue_stream_request(subscription, (uint64_t)limit + 1, NULL) != POLYGLUE_OK) {
        return 0;
    }

    for (int32_t number = 0; number <= limit; ++number) {
        pairs_stream_int32_event event;
        memset(&event, 0, sizeof(event));
        polyglue_status status = POLYGLUE_OK;
        C_AWAIT(status, pairs_stream_int32_take(subscription, &event));

        if (status != POLYGLUE_OK) {
            return 0;
        }

        const int ended = event.kind == POLYGLUE_STREAM_END;
        const int same = ended ? event.status == POLYGLUE_PROVIDER_FAILED : event.value == number;
        pairs_stream_int32_event_clear(&event);

        if (ended || !same) {
            return ended && same;
        }
    }

    return 0;
}

static int reads_numbers(polyglue_token subscription, int32_t count) {
    int same = polyglue_stream_request(subscription, (uint64_t)count + 1, NULL) == POLYGLUE_OK;

    for (int32_t number = 0; same && number < count; ++number) {
        same = reads(subscription, POLYGLUE_STREAM_ITEM, number, POLYGLUE_OK);
    }

    return same;
}

static polyglue_status verify_ends(const c_run* run) {
    static const char* const order_id = "streams.stream.ordering";
    static const char* const end_id = "streams.stream.terminal-state";
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    C_EXPECT(subscribe(pairs_flow_partner_stream_numbers(run->partner, 100, &source, NULL), &source, &subscription));
    const int ordered = reads_numbers(subscription, 100);
    const int ended = reads(subscription, POLYGLUE_STREAM_END, 0, POLYGLUE_OK);
    polyglue_stream_clear(&subscription);
    C_EXPECT(ordered ? passed(run, order_id, c_stream_usage) : fail(run, order_id, c_stream_usage, POLYGLUE_OK));
    C_EXPECT(subscribe(pairs_flow_partner_stream_and_fail(run->partner, &source, NULL), &source, &subscription));
    const int failed = reads_failure(subscription, 2);
    polyglue_stream_clear(&subscription);
    return ended && failed ? passed(run, end_id, c_stream_usage) : fail(run, end_id, c_stream_usage, POLYGLUE_OK);
}

/* The partner can be at most two numbers ahead of the requests, whatever time the reader takes. */
static int stays_close(const c_run* run, int32_t requested) {
    int32_t produced = 0;

    for (int pause = 0; pause < 30; ++pause) {
        c_thread_pause();
    }

    return pairs_flow_partner_produced_count(run->partner, &produced, NULL) == POLYGLUE_OK && produced <= requested + 2;
}

static polyglue_status verify_demand(const c_run* run) {
    static const char* const pressure_id = "streams.stream.backpressure";
    static const char* const slow_id = "streams.stream.slow-consumer";
    static const char* const cancel_id = "streams.stream.cancellation";
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    C_EXPECT(subscribe(pairs_flow_partner_stream_endlessly(run->partner, &source, NULL), &source, &subscription));
    int close = polyglue_stream_request(subscription, 2, NULL) == POLYGLUE_OK && stays_close(run, 2);
    close = close && reads(subscription, POLYGLUE_STREAM_ITEM, 0, POLYGLUE_OK) && reads(subscription, POLYGLUE_STREAM_ITEM, 1, POLYGLUE_OK);
    int slow = 1;

    for (int32_t number = 2; slow && number < 6; ++number) {
        slow = polyglue_stream_request(subscription, 1, NULL) == POLYGLUE_OK && reads(subscription, POLYGLUE_STREAM_ITEM, number, POLYGLUE_OK) && stays_close(run, number + 1);
    }

    const int streamed = becomes(run, pairs_flow_partner_is_streaming, 1);
    const int cancelled = streamed && polyglue_stream_cancel(subscription, NULL) == POLYGLUE_OK && becomes(run, pairs_flow_partner_is_streaming, 0);
    polyglue_stream_clear(&subscription);
    C_EXPECT(close ? passed(run, pressure_id, c_stream_usage) : fail(run, pressure_id, c_stream_usage, POLYGLUE_OK));
    C_EXPECT(slow ? passed(run, slow_id, c_stream_usage) : fail(run, slow_id, c_stream_usage, POLYGLUE_OK));
    return cancelled ? passed(run, cancel_id, c_stream_usage) : fail(run, cancel_id, c_stream_usage, POLYGLUE_OK);
}

polyglue_status c_host_verify_flows(polyglue_token partner, const char* provider, char* message, size_t size) {
    const c_run entry = {partner, provider, message, size};
    const c_run* const run = &entry;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(verify_values(run, context));
    C_EXPECT(verify_references(run, context));
    C_EXPECT(verify_scalars(run, context));
#ifndef __EMSCRIPTEN__
    C_EXPECT(verify_thread(run, context));
#endif
    C_EXPECT(verify_completion(run, context));
    C_EXPECT(verify_cancellation(run, context));
    C_EXPECT(verify_ends(run));
    return verify_demand(run);
}
