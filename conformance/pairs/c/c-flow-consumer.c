#include <pairs/buyer.h>
#include <pairs/counter.h>
#include <pairs/flow-partner.h>
#include <pairs/level.h>
#include <pairs/page-buyer.h>
#include <pairs/step.h>
#include <polyglue/stream.h>

#include "c-async.h"
#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-model-rules.h"
#include "c-objects.h"

#define C_PATIENCE 10000

static const char* const c_async_usage = "async";
static const char* const c_stream_usage = "callback-and-stream";
static const char* const c_every_category = "async.async.every-return-category";

typedef const polyglue_bytes_view* c_note;

/* Defines the check of an async operation that answers with the rule of its type. */
#define C_ANSWER_CHECK(name, type)                                                                            \
    static polyglue_status check_##name(const c_run* run, type value) {                                       \
        c_arena arena = {NULL};                                                                               \
        const type expected = c_next_##name(&arena, value);                                                   \
        polyglue_token operation = POLYGLUE_TOKEN_INIT;                                                       \
        polyglue_token owner = POLYGLUE_TOKEN_INIT;                                                           \
        type answer = {0};                                                                                    \
        polyglue_status status = pairs_flow_partner_answer_##name(run->partner, value, &operation, NULL);     \
        status = status == POLYGLUE_OK ? c_async_await(&operation, &answer, sizeof(answer), &owner) : status; \
        const int same = status == POLYGLUE_OK && c_same_##name(answer, expected);                            \
        polyglue_value_clear(&owner);                                                                         \
        c_arena_clear(&arena);                                                                                \
        return same ? POLYGLUE_OK : fail(run, c_every_category, #name, status);                               \
    }

C_ANSWER_CHECK(names, polyglue_list)
C_ANSWER_CHECK(page, pairs_page_buyer)
C_ANSWER_CHECK(note, c_note)
C_ANSWER_CHECK(outcome, polyglue_result)

static polyglue_status verify_values(const c_run* run) {
    const polyglue_bytes_view words[] = {polyglue_text("a"), polyglue_text("b")};
    const polyglue_bytes_view found = polyglue_text("found");
    const polyglue_bytes_view fine = polyglue_text("fine");
    const pairs_level high = PAIRS_LEVEL_HIGH;
    const pairs_buyer buyer = {words[0], PAIRS_LEVEL_LOW};
    C_EXPECT(check_names(run, (polyglue_list){words, C_COUNT(words)}));
    C_EXPECT(check_page(run, (pairs_page_buyer){{&buyer, 1}, 41}));
    C_EXPECT(check_note(run, NULL));
    C_EXPECT(check_note(run, &found));
    C_EXPECT(check_outcome(run, (polyglue_result){0, &fine}));
    return check_outcome(run, (polyglue_result){1, &high});
}

static polyglue_status verify_references(const c_run* run) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    pairs_counter_ref counter = POLYGLUE_TOKEN_INIT;
    pairs_step_ref step = POLYGLUE_TOKEN_INIT;
    int32_t total = 0;
    int32_t answer = 0;
    C_EXPECT(pairs_flow_partner_answer_counter(run->partner, polyglue_text("late"), &operation, NULL));
    polyglue_status status = c_async_await(&operation, &counter, sizeof(counter), NULL);
    const int counted = status == POLYGLUE_OK && pairs_counter_add(counter, 6, &total, NULL) == POLYGLUE_OK && total == 6;
    polyglue_provider_clear(&counter);

    if (!counted) {
        return fail(run, c_every_category, "counter", status);
    }

    C_EXPECT(pairs_flow_partner_answer_step(run->partner, 30, &operation, NULL));
    status = c_async_await(&operation, &step, sizeof(step), NULL);
    const int stepped = status == POLYGLUE_OK && pairs_step_call(step, 3, &answer, NULL) == POLYGLUE_OK && answer == 33;
    polyglue_provider_clear(&step);
    return stepped ? POLYGLUE_OK : fail(run, c_every_category, "step", status);
}

static polyglue_status verify_scalars(const c_run* run) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    C_EXPECT(pairs_flow_partner_answer_count(run->partner, 5, &operation, NULL));
    polyglue_status status = c_async_await(&operation, &answer, sizeof(answer), NULL);

    if (status != POLYGLUE_OK || answer != 6) {
        return fail(run, c_every_category, "count", status);
    }

    C_EXPECT(pairs_flow_partner_answer_nothing(run->partner, &operation, NULL));
    status = c_async_await(&operation, NULL, 0, NULL);
    return status == POLYGLUE_OK ? passed(run, c_every_category, c_async_usage) : fail(run, c_every_category, "nothing", status);
}

/* A page has one thread, so no other one can call the step there. */
#ifndef __EMSCRIPTEN__
static polyglue_status verify_thread(const c_run* run) {
    static const char* const id = "callbacks.callback.thread-affinity";
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    pairs_step_ref owner = POLYGLUE_TOKEN_INIT;
    c_step* step = NULL;
    int32_t answer = 0;
    C_EXPECT(c_step_create(10, &owner, &step));
    polyglue_status status = pairs_flow_partner_call_from_thread(run->partner, owner, 8, &operation, NULL);
    status = status == POLYGLUE_OK ? c_async_await(&operation, &answer, sizeof(answer), NULL) : status;
    const int called = status == POLYGLUE_OK && answer == 18 && step->calls == 1 && !c_thread_same(step->thread, c_thread_current());
    polyglue_provider_clear(&owner);
    return called ? passed(run, id, c_stream_usage) : fail(run, id, c_stream_usage, status);
}
#endif

static polyglue_status verify_completion(const c_run* run) {
    static const char* const inline_id = "async.async.inline-completion";
    static const char* const delayed_id = "async.async.delayed-completion";
    static const char* const error_id = "async.async.error";
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    C_EXPECT(pairs_flow_partner_answer_at_once(run->partner, 7, &operation, NULL));
    polyglue_status status = c_async_await(&operation, &answer, sizeof(answer), NULL);

    if (status != POLYGLUE_OK || answer != 7) {
        return fail(run, inline_id, c_async_usage, status);
    }

    C_EXPECT(passed(run, inline_id, c_async_usage));
    C_EXPECT(pairs_flow_partner_answer_when_open(run->partner, 8, &operation, NULL));

    for (int pause = 0; pause < 20; ++pause) {
        c_thread_pause();
    }

    const polyglue_status early = polyglue_async_take(operation, &answer, sizeof(answer), NULL, NULL);
    const polyglue_status opened = pairs_flow_partner_open(run->partner, NULL);
    status = c_async_await(&operation, &answer, sizeof(answer), NULL);

    if (early != POLYGLUE_NOT_READY || opened != POLYGLUE_OK || status != POLYGLUE_OK || answer != 8) {
        return fail(run, delayed_id, c_async_usage, status);
    }

    C_EXPECT(passed(run, delayed_id, c_async_usage));
    C_EXPECT(pairs_flow_partner_fail(run->partner, &operation, NULL));
    status = c_async_await(&operation, &answer, sizeof(answer), NULL);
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

/* The cancelled call ends for its caller at once, and the partner ends the work itself. */
static polyglue_status verify_cancellation(const c_run* run) {
    static const char* const id = "async.async.cancellation";
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t answer = 0;
    C_EXPECT(pairs_flow_partner_run_endlessly(run->partner, &operation, NULL));
    const int started = becomes(run, pairs_flow_partner_is_running, 1);
    const polyglue_status requested = polyglue_async_cancel(operation, NULL);
    const polyglue_status status = c_async_await(&operation, &answer, sizeof(answer), NULL);
    C_EXPECT(pairs_flow_partner_stop(run->partner, NULL));
    const int cancelled = started && requested == POLYGLUE_OK && status == POLYGLUE_CANCELLED && becomes(run, pairs_flow_partner_is_running, 0);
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

/* Waits for the next item of a stream and answers with its status. A stream that ended has no item. */
static polyglue_status next_number(polyglue_token subscription, uint8_t* present, int32_t* number) {
    polyglue_status status = polyglue_stream_take(subscription, present, number, sizeof(*number), NULL, NULL);

    for (int patience = C_PATIENCE; patience > 0 && status == POLYGLUE_NOT_READY; --patience) {
        c_thread_pause();
        status = polyglue_stream_take(subscription, present, number, sizeof(*number), NULL, NULL);
    }

    return status;
}

static int reads(polyglue_token subscription, int32_t expected) {
    uint8_t present = 0;
    int32_t number = 0;
    return next_number(subscription, &present, &number) == POLYGLUE_OK && present && number == expected;
}

static int ends(polyglue_token subscription) {
    uint8_t present = 1;
    int32_t number = 0;
    return next_number(subscription, &present, &number) == POLYGLUE_OK && !present;
}

/* Reads the numbers that arrive before the failure, which drops the ones that were still waiting. */
static int reads_failure(polyglue_token subscription, int32_t limit) {
    polyglue_status status = polyglue_stream_request(subscription, (uint64_t)limit + 1, NULL);

    for (int32_t expected = 0; status == POLYGLUE_OK && expected <= limit; ++expected) {
        uint8_t present = 0;
        int32_t number = 0;
        status = next_number(subscription, &present, &number);

        if (status == POLYGLUE_OK && (!present || number != expected)) {
            return 0;
        }
    }

    return status == POLYGLUE_PROVIDER_FAILED;
}

static int reads_numbers(polyglue_token subscription, int32_t count) {
    int same = polyglue_stream_request(subscription, (uint64_t)count + 1, NULL) == POLYGLUE_OK;

    for (int32_t number = 0; same && number < count; ++number) {
        same = reads(subscription, number);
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
    const int ended = ends(subscription);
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
    close = close && reads(subscription, 0) && reads(subscription, 1);
    int slow = 1;

    for (int32_t number = 2; slow && number < 6; ++number) {
        slow = polyglue_stream_request(subscription, 1, NULL) == POLYGLUE_OK && reads(subscription, number) && stays_close(run, number + 1);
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
    C_EXPECT(verify_values(run));
    C_EXPECT(verify_references(run));
    C_EXPECT(verify_scalars(run));
#ifndef __EMSCRIPTEN__
    C_EXPECT(verify_thread(run));
#endif
    C_EXPECT(verify_completion(run));
    C_EXPECT(verify_cancellation(run));
    C_EXPECT(verify_ends(run));
    return verify_demand(run);
}
