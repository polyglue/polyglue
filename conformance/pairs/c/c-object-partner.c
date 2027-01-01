#include <pairs/counter.h>
#include <pairs/named-counter.h>
#include <pairs/object-partner.h>
#include <pairs/step.h>
#include <stdio.h>

#include "c-host.h"
#include "c-objects.h"

/* The steps this partner holds. The late one is only borrowed and ended with its call, so only a failed call can use it. */
static pairs_step_ref kept_step = POLYGLUE_TOKEN_INIT;
static pairs_step_ref late_step = POLYGLUE_TOKEN_INIT;

/* Submits a new object and releases the reference of this host, because the result keeps its own. */
static polyglue_status submit_owner(polyglue_status status, polyglue_token owner, polyglue_reply* reply, polyglue_error_details** details) {
    if (status != POLYGLUE_OK) {
        return status;
    }

    status = polyglue_submit(reply, &owner, sizeof(owner), details);
    polyglue_provider_release(owner, NULL);
    return status;
}

static polyglue_status create_counter(void* cookie, polyglue_bytes_view label, int32_t start, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    pairs_counter_ref counter = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_counter_create(label, start, &counter, NULL);
    return submit_owner(status, counter, reply, details);
}

static polyglue_status create_named(void* cookie, polyglue_bytes_view label, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    pairs_named_counter_ref counter = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_named_create(label, name, &counter, NULL);
    return submit_owner(status, counter, reply, details);
}

static polyglue_status echo_counter(void* cookie, pairs_counter_ref counter, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &counter, sizeof(counter), details);
}

/* Submits the label and the new total of a counter. The label already holds the name of the owner when the counter has one. */
static polyglue_status submit_total(pairs_counter_ref counter, const char* label, int32_t amount, polyglue_reply* reply, polyglue_error_details** details) {
    char answer[80];
    int32_t total = 0;
    const polyglue_status status = pairs_counter_add(counter, amount, &total, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    snprintf(answer, sizeof(answer), "%s:%d", label, (int)total);
    const polyglue_bytes_view result = polyglue_text(answer);
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status use_counter(void* cookie, pairs_counter_ref counter, int32_t amount, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    char label[32];
    polyglue_bytes_view view = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = pairs_counter_label(counter, &view, &owner, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    snprintf(label, sizeof(label), "%.*s", (int)view.size, (const char*)view.data);
    polyglue_value_clear(&owner);
    return submit_total(counter, label, amount, reply, details);
}

static polyglue_status use_named(void* cookie, pairs_named_counter_ref counter, int32_t amount, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    char label[64];
    polyglue_bytes_view view = {NULL, 0};
    polyglue_bytes_view name = {NULL, 0};
    polyglue_token viewOwner = POLYGLUE_TOKEN_INIT;
    polyglue_token nameOwner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = pairs_counter_label(counter, &view, &viewOwner, details);

    if (status == POLYGLUE_OK) {
        status = pairs_named_counter_owner(counter, &name, &nameOwner, details);
    }

    if (status == POLYGLUE_OK) {
        snprintf(label, sizeof(label), "%.*s:%.*s", (int)view.size, (const char*)view.data, (int)name.size, (const char*)name.data);
    }

    polyglue_value_clear(&viewOwner);
    polyglue_value_clear(&nameOwner);
    return status == POLYGLUE_OK ? submit_total(counter, label, amount, reply, details) : status;
}

static polyglue_status call_scoped(void* cookie, pairs_step_ref step, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t sum = 0;

    for (int32_t value = 1; value <= 3; ++value) {
        int32_t answer = 0;
        const polyglue_status status = pairs_step_call(step, value, &answer, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        sum += answer;
    }

    late_step = step;
    return polyglue_submit(reply, &sum, sizeof(sum), details);
}

static polyglue_status refuses_late_step(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t answer = 0;
    const uint8_t refused = pairs_step_call(late_step, 1, &answer, NULL) != POLYGLUE_OK;
    return polyglue_submit(reply, &refused, sizeof(refused), details);
}

static polyglue_status keep(void* cookie, pairs_step_ref step, polyglue_error_details** details) {
    (void)cookie;
    polyglue_provider_clear(&kept_step);
    return polyglue_provider_retain(step, &kept_step, details);
}

static polyglue_status call_kept(void* cookie, int32_t value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t answer = 0;
    const polyglue_status status = pairs_step_call(kept_step, value, &answer, details);
    return status == POLYGLUE_OK ? polyglue_submit(reply, &answer, sizeof(answer), details) : status;
}

static polyglue_status forget(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_provider_clear(&kept_step);
    return POLYGLUE_OK;
}

static polyglue_status create_step(void* cookie, int32_t amount, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    pairs_step_ref step = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_step_create(amount, &step, NULL);
    return submit_owner(status, step, reply, details);
}

polyglue_status c_host_object_partner(polyglue_token* partner) {
    /* A named counter returns as its base interface with the same reference. */
    static const pairs_object_partner_table table = {
        create_counter,
        create_named,
        echo_counter,
        echo_counter,
        use_counter,
        use_named,
        call_scoped,
        refuses_late_step,
        keep,
        call_kept,
        forget,
        create_step,
    };
    return pairs_object_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
