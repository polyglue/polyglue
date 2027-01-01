#include "array-fixture.h"

#include <arrays/recording.h>
#include <arrays/store.h>
#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                  \
    do {                                                                                  \
        if (!(condition)) {                                                               \
            fprintf(stderr, "Array check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                      \
        }                                                                                 \
    } while (0)

typedef struct array_work {
    polyglue_completion completion;
    polyglue_bytes_view label;
    polyglue_list readings;
} array_work;

static polyglue_status echo(void* cookie, arrays_recording input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status wide(void* cookie, polyglue_list input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status inspect(void* cookie, const polyglue_list* input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    static const uint8_t flags[] = {1, 0};
    const polyglue_list failure = {flags, 2};
    const polyglue_result result = {input == NULL, input == NULL ? &failure : input};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status complete_measure(polyglue_completion completion, polyglue_list readings) {
    CHECK(polyglue_async_complete(completion, &readings, sizeof(readings), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, NULL);
}

static polyglue_status measure(void* cookie, polyglue_bytes_view label, polyglue_list readings, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    CHECK(label.size == 1 && label.data[0] == 'x');
    CHECK(readings.count == 2 && (uintptr_t)readings.items % _Alignof(double) == 0);

    if (cookie != NULL) {
        *(array_work*)cookie = (array_work){completion, label, readings};
        return POLYGLUE_OK;
    }

    return complete_measure(completion, readings);
}

static polyglue_status implement(void* cookie, polyglue_token* self) {
    static const arrays_store_table table = {echo, wide, inspect, measure};
    return arrays_store_implement(&table, cookie, NULL, NULL, self, NULL);
}

polyglue_status array_fixture_create(polyglue_token* self) {
    return implement(NULL, self);
}

static int same_bools(polyglue_list list) {
    const uint8_t* values = list.items;
    return list.count == 2 && values[0] == 1 && values[1] == 0;
}

static int same_doubles(polyglue_list list) {
    const double* values = list.items;
    return list.count == 2 && values[0] == 0.5 && values[1] == -8.0;
}

int array_fixture_check(polyglue_token store) {
    const uint8_t enabled[] = {1, 0, 2};
    const float sample = 1.5f;
    const polyglue_list samples = {&sample, 1};
    arrays_recording input = {polyglue_text("x"), {enabled, 2}, &samples};
    arrays_recording recording;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(arrays_store_echo(store, input, &recording, &owner, NULL) == POLYGLUE_OK);
    CHECK(same_bools(recording.enabled) && recording.samples != NULL && *(const float*)recording.samples->items == 1.5f);

    /* A call never writes over a reference that its output still holds, and says so. */
    polyglue_error_details* details = NULL;
    CHECK(arrays_store_echo(store, input, &recording, &owner, &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(strstr((const char*)polyglue_error_details_message(details).data, "The output token is not empty") != NULL);
    polyglue_error_details_destroy(details);
    polyglue_value_clear(&owner);

    input.enabled.count = 3;
    CHECK(arrays_store_echo(store, input, &recording, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_value_is_empty(owner));

    const uint64_t large[] = {UINT64_MAX, UINT64_C(9007199254740993)};
    polyglue_list output;
    CHECK(arrays_store_wide(store, (polyglue_list){large, 2}, &output, &owner, NULL) == POLYGLUE_OK);
    CHECK(output.count == 2 && memcmp(output.items, large, sizeof(large)) == 0);
    polyglue_value_clear(&owner);

    polyglue_result inspected;
    CHECK(arrays_store_inspect(store, NULL, &inspected, &owner, NULL) == POLYGLUE_OK);
    CHECK(inspected.failed == 1 && same_bools(*(const polyglue_list*)inspected.value));
    polyglue_value_clear(&owner);

    const double readings[] = {0.5, -8.0};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(arrays_store_measure(store, polyglue_text("x"), (polyglue_list){readings, 2}, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &output, sizeof(output), &owner, NULL) == POLYGLUE_OK && same_doubles(output));
    polyglue_value_clear(&owner);
    return polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK;
}

int array_fixture_check_deferred(void) {
    array_work work = {0};
    polyglue_token store = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_list output;
    uint8_t label[] = {'x'};
    double readings[] = {0.5, -8.0};

    CHECK(implement(&work, &store) == POLYGLUE_OK);
    CHECK(arrays_store_measure(store, (polyglue_bytes_view){label, 1}, (polyglue_list){readings, 2}, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &output, sizeof(output), &owner, NULL) == POLYGLUE_NOT_READY);

    // The call owns its arguments until it ends, so the caller can reuse its memory at once.
    label[0] = 'y';
    readings[0] = -1.0;
    CHECK(work.label.data[0] == 'x' && same_doubles(work.readings));
    CHECK(complete_measure(work.completion, work.readings) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &output, sizeof(output), &owner, NULL) == POLYGLUE_OK && same_doubles(output));
    polyglue_value_clear(&owner);
    return polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK && polyglue_provider_release(store, NULL) == POLYGLUE_OK;
}
