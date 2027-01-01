#include "c-objects.h"

#include <pairs/counter.h>
#include <pairs/named-counter.h>
#include <pairs/step.h>
#include <stdlib.h>
#include <string.h>

static polyglue_status counter_label(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_bytes_view label = polyglue_text(((const c_counter*)cookie)->label);
    return polyglue_submit(reply, &label, sizeof(label), details);
}

static polyglue_status counter_add(void* cookie, int32_t amount, polyglue_reply* reply, polyglue_error_details** details) {
    c_counter* const counter = (c_counter*)cookie;
    counter->total += amount;
    return polyglue_submit(reply, &counter->total, sizeof(counter->total), details);
}

static polyglue_status counter_owner(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_bytes_view owner = polyglue_text(((const c_counter*)cookie)->owner);
    return polyglue_submit(reply, &owner, sizeof(owner), details);
}

static polyglue_status add_amount(void* cookie, int32_t value, polyglue_reply* reply, polyglue_error_details** details) {
    c_step* const step = (c_step*)cookie;
    const int32_t answer = value + step->amount;
    ++step->calls;
    step->thread = c_thread_current();
    return polyglue_submit(reply, &answer, sizeof(answer), details);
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

static const pairs_counter_table counter_table = {counter_label, counter_add};
static const pairs_named_counter_table named_table = {counter_label, counter_add, counter_owner};

/* Gives the state of an object that has a reference, and frees the memory of one that has none. */
static polyglue_status finish_counter(polyglue_status status, c_counter* counter, c_counter** state) {
    if (status != POLYGLUE_OK) {
        free(counter);
    } else if (state) {
        *state = counter;
    }

    return status;
}

polyglue_status c_counter_create(polyglue_bytes_view label, int32_t start, polyglue_token* owner, c_counter** state) {
    c_counter* const counter = (c_counter*)calloc(1, sizeof(*counter));

    if (!counter || !copy_text(counter->label, sizeof(counter->label), label)) {
        free(counter);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    counter->total = start;
    return finish_counter(pairs_counter_implement(&counter_table, counter, free, NULL, owner, NULL), counter, state);
}

polyglue_status c_named_create(polyglue_bytes_view label, polyglue_bytes_view name, polyglue_token* owner, c_counter** state) {
    c_counter* const counter = (c_counter*)calloc(1, sizeof(*counter));

    if (!counter || !copy_text(counter->label, sizeof(counter->label), label) || !copy_text(counter->owner, sizeof(counter->owner), name)) {
        free(counter);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return finish_counter(pairs_named_counter_implement(&named_table, counter, free, NULL, owner, NULL), counter, state);
}

polyglue_status c_step_create(int32_t amount, polyglue_token* owner, c_step** state) {
    c_step* const step = (c_step*)calloc(1, sizeof(*step));

    if (!step) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    step->amount = amount;
    const polyglue_status status = pairs_step_implement(add_amount, step, free, NULL, owner, NULL);

    if (status != POLYGLUE_OK) {
        free(step);
        return status;
    }

    if (state) {
        *state = step;
    }

    return POLYGLUE_OK;
}
