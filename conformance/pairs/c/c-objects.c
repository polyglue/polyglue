#include "c-objects.h"

#include <stdlib.h>
#include <string.h>

static polyglue_status POLYGLUE_CALL counter_label(void* cookie, pairs_counter_label_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;
    return submit(resultCookie, polyglue_error_text(((const c_counter*)cookie)->label));
}

static polyglue_status POLYGLUE_CALL counter_add(void* cookie, int32_t amount, int32_t* result, polyglue_error_details** details) {
    c_counter* const counter = (c_counter*)cookie;
    (void)details;
    counter->total += amount;
    *result = counter->total;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL counter_owner(void* cookie, pairs_named_counter_owner_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;
    return submit(resultCookie, polyglue_error_text(((const c_counter*)cookie)->owner));
}

static polyglue_status POLYGLUE_CALL step_invoke(void* cookie, int32_t value, int32_t* result, polyglue_error_details** details) {
    c_step* const step = (c_step*)cookie;
    (void)details;
    ++step->calls;
    step->thread = c_thread_current();
    *result = value + step->amount;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL release_memory(void* cookie) {
    free(cookie);
}

static int copy_text(char* target, size_t size, polyglue_bytes_view text) {
    if (text.size >= size) {
        return 0;
    }

    if (text.size > 0) {
        memcpy(target, text.data, (size_t)text.size);
    }

    target[text.size] = '\0';
    return 1;
}

static const pairs_counter_table counter_table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_counter_table)}, counter_label, counter_add};
static const pairs_named_counter_table named_table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_named_counter_table)}, {{POLYGLUE_ABI_VERSION, sizeof(pairs_counter_table)}, counter_label, counter_add}, counter_owner};
static const pairs_step_table step_table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_step_table)}, step_invoke};

/* A failed bind leaves the memory with this host, so it frees it. */
static polyglue_status finish_counter(c_counter* counter, int named, polyglue_token* owner, c_counter** state) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = named ? pairs_named_counter_bind(context, &named_table, counter, release_memory, owner) : pairs_counter_bind(context, &counter_table, counter, release_memory, owner);
    }

    if (status != POLYGLUE_OK) {
        free(counter);
        return status;
    }

    if (state) {
        *state = counter;
    }

    return POLYGLUE_OK;
}

polyglue_status c_counter_create(polyglue_bytes_view label, int32_t start, polyglue_token* owner, c_counter** state) {
    c_counter* const counter = (c_counter*)calloc(1, sizeof(*counter));

    if (!counter || !copy_text(counter->label, sizeof(counter->label), label)) {
        free(counter);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    counter->total = start;
    return finish_counter(counter, 0, owner, state);
}

polyglue_status c_named_create(polyglue_bytes_view label, polyglue_bytes_view name, polyglue_token* owner, c_counter** state) {
    c_counter* const counter = (c_counter*)calloc(1, sizeof(*counter));

    if (!counter || !copy_text(counter->label, sizeof(counter->label), label) || !copy_text(counter->owner, sizeof(counter->owner), name)) {
        free(counter);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return finish_counter(counter, 1, owner, state);
}

polyglue_status c_step_create(int32_t amount, polyglue_token* owner, c_step** state) {
    c_step* const step = (c_step*)calloc(1, sizeof(*step));

    if (!step) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    step->amount = amount;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = pairs_step_bind(context, &step_table, step, release_memory, owner);
    }

    if (status != POLYGLUE_OK) {
        free(step);
        return status;
    }

    if (state) {
        *state = step;
    }

    return POLYGLUE_OK;
}
