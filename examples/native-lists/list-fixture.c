#include "list-fixture.h"

#include <lists/envelope.h>
#include <lists/scalars.h>
#include <lists/store.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                   \
    do {                                                                                   \
        if (!(condition)) {                                                                \
            fprintf(stderr, "List interop failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                       \
        }                                                                                  \
    } while (0)

typedef struct list_work {
    int active;
    polyglue_completion completion;
    polyglue_bytes_view label;
    polyglue_list values;
} list_work;

static list_work pending;

static polyglue_status echo(void* cookie, lists_envelope input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status names(void* cookie, polyglue_list input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status check(void* cookie, polyglue_list input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_bytes_view text = polyglue_text("ok");
    const polyglue_list accepted = {&text, 1};
    const polyglue_result result = {input.count != 0, input.count != 0 ? &input : &accepted};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status later(void* cookie, polyglue_bytes_view label, polyglue_list values, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    CHECK(!pending.active);
    pending = (list_work){1, completion, label, values};
    return POLYGLUE_OK;
}

static polyglue_status scalars(void* cookie, lists_scalars input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status bits(void* cookie, polyglue_list input, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    CHECK(polyglue_async_complete(completion, &input, sizeof(input), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

polyglue_status create_c_list_store(polyglue_token* store) {
    static const lists_store_table table = {echo, names, check, later, scalars, bits};
    return lists_store_implement(&table, NULL, NULL, NULL, store, NULL);
}

static int same_items(polyglue_list list) {
    const polyglue_bytes_view* items = list.items;
    return list.count == 2 && items[0].size == 3 && memcmp(items[0].data, "a\0b", 3) == 0 && items[1].size == 0;
}

void complete_c_list_call(void) {
    CHECK(pending.active && pending.label.size == 1 && pending.label.data[0] == 'x');
    CHECK((uintptr_t)pending.values.items % _Alignof(polyglue_bytes_view) == 0 && same_items(pending.values));
    CHECK(polyglue_async_complete(pending.completion, &pending.values, sizeof(pending.values), NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_end(pending.completion, NULL) == POLYGLUE_OK);
    pending = (list_work){0};
}

void check_c_list_consumer(polyglue_token store) {
    uint8_t data[] = {'a', 0, 'b'};
    const polyglue_bytes_view items[] = {{data, 3}, {NULL, 0}};
    polyglue_list result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_names(store, (polyglue_list){items, 2}, &result, &owner, NULL) == POLYGLUE_OK);
    data[0] = 0xff;
    CHECK(same_items(result));
    polyglue_value_clear(&owner);
    CHECK(lists_store_names(store, (polyglue_list){items, 2}, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(owner));
}

void check_c_list_capture(polyglue_token store) {
    uint8_t label = 'x';
    uint8_t text[] = {'a', 0, 'b'};
    polyglue_bytes_view items[] = {{text, 3}, {NULL, 0}};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_later(store, (polyglue_bytes_view){&label, 1}, (polyglue_list){items, 2}, &operation, NULL) == POLYGLUE_OK);
    label = 0;
    text[0] = 'q';
    items[0] = (polyglue_bytes_view){0};
    complete_c_list_call();

    // The owner keeps the result after the operation is released.
    polyglue_list result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(same_items(result));
    polyglue_value_clear(&owner);
}

void check_c_list_results(polyglue_token store) {
    static const uint8_t bytes[] = {0xff, 0};
    const polyglue_bytes_view blobs[] = {{bytes, 2}, {NULL, 0}};
    const polyglue_list input = {blobs, 2};
    polyglue_result result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_check(store, (polyglue_list){NULL, 0}, &result, &owner, NULL) == POLYGLUE_OK && result.failed == 0);
    const polyglue_list* accepted = result.value;
    const polyglue_bytes_view* text = accepted->items;
    CHECK(accepted->count == 1 && text->size == 2 && memcmp(text->data, "ok", 2) == 0);
    polyglue_value_clear(&owner);

    CHECK(lists_store_check(store, input, &result, &owner, NULL) == POLYGLUE_OK && result.failed == 1);
    const polyglue_list* refused = result.value;
    const polyglue_bytes_view* copies = refused->items;
    CHECK(refused->count == 2 && copies[0].size == 2 && memcmp(copies[0].data, bytes, 2) == 0 && copies[1].size == 0);
    polyglue_value_clear(&owner);

    const lists_batch batch = {polyglue_text("x"), {NULL, 0}, &input};
    lists_envelope envelope;
    CHECK(lists_store_echo(store, (lists_envelope){&batch}, &envelope, &owner, NULL) == POLYGLUE_OK);
    CHECK(envelope.payload != NULL && envelope.payload->names.count == 0 && envelope.payload->blobs != NULL && envelope.payload->blobs->count == 2);
    polyglue_value_clear(&owner);
    CHECK(lists_store_echo(store, (lists_envelope){NULL}, &envelope, &owner, NULL) == POLYGLUE_OK && envelope.payload == NULL);
    polyglue_value_clear(&owner);
}

static void check_scalars(polyglue_token store) {
    static const uint8_t choices[] = {1, 0};
    static const uint64_t exact[] = {UINT64_MAX, UINT64_C(9007199254740993)};
    static const float numbers[] = {-0.0f, 1.5f};
    const polyglue_list readings = {numbers, 2};
    const lists_scalars input = {{choices, 2}, {exact, 2}, &readings, NULL};
    lists_scalars output;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_scalars(store, input, &output, &owner, NULL) == POLYGLUE_OK);
    CHECK(output.choices.count == 2 && memcmp(output.choices.items, choices, sizeof(choices)) == 0);
    CHECK(output.values.count == 2 && memcmp(output.values.items, exact, sizeof(exact)) == 0);
    CHECK(output.readings != NULL && output.readings->count == 2 && memcmp(output.readings->items, numbers, sizeof(numbers)) == 0);
    CHECK(output.reference == NULL);
    polyglue_value_clear(&owner);
}

void check_c_scalar_lists(polyglue_token store) {
    uint8_t values[] = {1, 0, 1};
    polyglue_list result;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_bits(store, (polyglue_list){values, 3}, &operation, NULL) == POLYGLUE_OK);
    values[0] = 2;
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    const uint8_t* copies = result.items;
    CHECK(result.count == 3 && copies[0] == 1 && copies[1] == 0 && copies[2] == 1);
    polyglue_value_clear(&owner);

    operation = (polyglue_token)POLYGLUE_TOKEN_INIT;
    CHECK(lists_store_bits(store, (polyglue_list){values, 3}, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(operation));
    check_scalars(store);
}
