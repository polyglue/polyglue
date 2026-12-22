#include <stdio.h>
#include <string.h>

#include "c-host.h"
#include "c-objects.h"

/* The steps this partner holds. The late one is a lease that ended with its call, so only a failed call can use it. */
static polyglue_token kept_step = POLYGLUE_TOKEN_INIT;
static polyglue_token late_step = POLYGLUE_TOKEN_INIT;

typedef struct c_text {
    char data[32];
} c_text;

static polyglue_status POLYGLUE_CALL copy_text(void* cookie, polyglue_bytes_view view) {
    c_text* const text = (c_text*)cookie;

    if (view.size >= sizeof(text->data)) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    memcpy(text->data, view.data, (size_t)view.size);
    text->data[view.size] = '\0';
    return POLYGLUE_OK;
}

/* Copies the text of a value that a call returned and releases the value. */
static polyglue_status take_text(polyglue_status status, polyglue_token* owner, c_text* text) {
    if (status == POLYGLUE_OK) {
        status = polyglue_value_read(*owner, POLYGLUE_VALUE_UTF8, copy_text, text, NULL);
    }

    polyglue_value_clear(owner);
    return status;
}

/* Submits a new object and releases the reference of this host, because the submission keeps its own. */
static polyglue_status submit_owner(polyglue_status status, polyglue_token owner, polyglue_status(POLYGLUE_CALL* submit)(void*, polyglue_token), void* resultCookie) {
    if (status != POLYGLUE_OK) {
        return status;
    }

    status = submit(resultCookie, owner);
    polyglue_provider_release(owner, NULL);
    return status;
}

static polyglue_status POLYGLUE_CALL create_counter(void* cookie, polyglue_bytes_view label, int32_t start, pairs_object_partner_create_counter_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_counter_create(label, start, &owner, NULL);
    return submit_owner(status, owner, submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL create_named(void* cookie, polyglue_bytes_view label, polyglue_bytes_view name, pairs_object_partner_create_named_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_named_create(label, name, &owner, NULL);
    return submit_owner(status, owner, submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL echo_counter(void* cookie, polyglue_token counter, pairs_object_partner_echo_counter_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, counter);
}

static polyglue_status POLYGLUE_CALL echo_named(void* cookie, polyglue_token counter, pairs_object_partner_echo_named_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, counter);
}

static polyglue_status POLYGLUE_CALL use_counter(void* cookie, polyglue_token counter, int32_t amount, pairs_object_partner_use_counter_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    polyglue_token label = POLYGLUE_TOKEN_INIT;
    c_text labelText;
    char answer[80];
    int32_t total = 0;
    polyglue_status status = take_text(pairs_counter_label(counter, &label, details), &label, &labelText);

    if (status == POLYGLUE_OK) {
        status = pairs_counter_add(counter, amount, &total, details);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    snprintf(answer, sizeof(answer), "%s:%d", labelText.data, (int)total);
    return submit(resultCookie, polyglue_error_text(answer));
}

static polyglue_status POLYGLUE_CALL use_named(void* cookie, polyglue_token counter, int32_t amount, pairs_object_partner_use_named_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    polyglue_token label = POLYGLUE_TOKEN_INIT;
    polyglue_token name = POLYGLUE_TOKEN_INIT;
    c_text labelText;
    c_text nameText;
    char answer[80];
    int32_t total = 0;
    polyglue_status status = take_text(pairs_counter_label(counter, &label, details), &label, &labelText);

    if (status == POLYGLUE_OK) {
        status = take_text(pairs_named_counter_owner(counter, &name, details), &name, &nameText);
    }

    if (status == POLYGLUE_OK) {
        status = pairs_counter_add(counter, amount, &total, details);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    snprintf(answer, sizeof(answer), "%s:%s:%d", labelText.data, nameText.data, (int)total);
    return submit(resultCookie, polyglue_error_text(answer));
}

static polyglue_status POLYGLUE_CALL call_scoped(void* cookie, polyglue_token step, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    int32_t sum = 0;

    for (int32_t value = 1; value <= 3; ++value) {
        int32_t answer = 0;
        const polyglue_status status = pairs_step_invoke(step, value, &answer, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        sum += answer;
    }

    late_step = step;
    *result = sum;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL refuses_late_step(void* cookie, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    int32_t answer = 0;
    *result = pairs_step_invoke(late_step, 1, &answer, NULL) == POLYGLUE_OK ? 0 : 1;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL keep(void* cookie, polyglue_token step, polyglue_error_details** details) {
    (void)cookie;
    polyglue_provider_clear(&kept_step);
    return polyglue_provider_retain(step, &kept_step, details);
}

static polyglue_status POLYGLUE_CALL call_kept(void* cookie, int32_t value, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    return pairs_step_invoke(kept_step, value, result, details);
}

static polyglue_status POLYGLUE_CALL forget(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_provider_clear(&kept_step);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL call_once(void* cookie, polyglue_token step, int32_t value, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    int32_t answer = 0;
    const polyglue_status status = pairs_step_invoke(step, value, &answer, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    *result = pairs_step_invoke(step, value, &answer, NULL) == POLYGLUE_OK ? 0 : 1;
    return POLYGLUE_OK;
}

typedef struct c_thread_call {
    polyglue_token step;
    int32_t value;
    int32_t answer;
    polyglue_status status;
} c_thread_call;

static void invoke_on_thread(void* argument) {
    c_thread_call* const call = (c_thread_call*)argument;
    call->status = pairs_step_invoke(call->step, call->value, &call->answer, NULL);
}

static polyglue_status POLYGLUE_CALL call_from_thread(void* cookie, polyglue_token step, int32_t value, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_thread_call call = {step, value, 0, POLYGLUE_PROVIDER_FAILED};

    if (!c_thread_run(invoke_on_thread, &call)) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *result = call.answer;
    return call.status;
}

static polyglue_status POLYGLUE_CALL create_step(void* cookie, int32_t amount, pairs_object_partner_create_step_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = c_step_create(amount, &owner, NULL);
    return submit_owner(status, owner, submit, resultCookie);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_object_partner(polyglue_token* partner) {
    static const pairs_object_partner_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(pairs_object_partner_table)},
        create_counter,
        create_named,
        echo_counter,
        echo_named,
        use_counter,
        use_named,
        call_scoped,
        refuses_late_step,
        keep,
        call_kept,
        forget,
        call_once,
        call_from_thread,
        create_step,
    };
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_object_partner_bind(context, &table, NULL, destroy, partner) : status;
}
