#include "list-fixture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                                   \
    do {                                                                                   \
        if (!(condition)) {                                                                \
            fprintf(stderr, "List interop failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                       \
        }                                                                                  \
    } while (0)

static polyglue_token pendingCompletion;
static polyglue_token pendingExecution;
static polyglue_bytes_view pendingLabel;
static polyglue_lists_list_string pendingValues;

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_lists_value_envelope input, polyglue_submit_polyglue_lists_call_store_echo submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(output, input);
}

static polyglue_status POLYGLUE_CALL names(void* cookie, polyglue_lists_list_string input, polyglue_submit_polyglue_lists_call_store_names submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(output, input);
}

static polyglue_status POLYGLUE_CALL check(void* cookie, polyglue_lists_list_bytes input, polyglue_submit_polyglue_lists_call_store_check submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;

    if (input.count != 0) {
        return submit(output, polyglue_lists_result_11_list_string_list_bytes_failure(input));
    }

    const polyglue_bytes_view accepted = {(const uint8_t*)"ok", 2};
    return submit(output, polyglue_lists_result_11_list_string_list_bytes_success((polyglue_lists_list_string){&accepted, 1}));
}

static polyglue_status POLYGLUE_CALL later(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view label, polyglue_lists_list_string values) {
    (void)cookie;
    CHECK(polyglue_value_is_empty(pendingExecution));
    pendingCompletion = completion;
    pendingExecution = execution;
    pendingLabel = label;
    pendingValues = values;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL scalars(void* cookie, polyglue_lists_value_scalars input, polyglue_submit_polyglue_lists_call_store_scalars submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(output, input);
}

static polyglue_status POLYGLUE_CALL bits(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_lists_list_bool input) {
    (void)cookie;
    CHECK(polyglue_lists_async_store_bits_complete(completion, input) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

polyglue_status bind_c_list_store(polyglue_token context, polyglue_token* owner) {
    static const polyglue_lists_interface_store_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, names, check, later, scalars, bits};
    return polyglue_lists_interface_store_bind(context, &table, NULL, destroy, owner);
}

void complete_c_list_call(void) {
    CHECK(pendingLabel.size == 1 && pendingLabel.data[0] == 'x');
    CHECK(pendingValues.count == 2 && (uintptr_t)pendingValues.elements % _Alignof(polyglue_bytes_view) == 0);
    CHECK(pendingValues.elements[0].size == 3 && memcmp(pendingValues.elements[0].data, "a\0b", 3) == 0);
    CHECK(pendingValues.elements[1].size == 0);
    CHECK(polyglue_lists_async_store_later_complete(pendingCompletion, pendingValues) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(pendingExecution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(pendingExecution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(pendingCompletion) == POLYGLUE_OK);
    pendingCompletion = (polyglue_token){0};
    pendingExecution = (polyglue_token){0};
}

static polyglue_status POLYGLUE_CALL check_items(void* cookie, const polyglue_list_access* list) {
    (void)cookie;
    CHECK(polyglue_list_count(list) == 2);
    polyglue_bytes_view item = {0};
    CHECK(polyglue_list_get(list, 0, &item) == POLYGLUE_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    CHECK(polyglue_list_get(list, 1, &item) == POLYGLUE_OK && item.size == 0);
    return POLYGLUE_OK;
}

void check_c_list_consumer(polyglue_token owner) {
    uint8_t data[] = {'a', 0, 'b'};
    polyglue_bytes_view items[] = {{data, 3}, {NULL, 0}};
    polyglue_token result = {0};
    CHECK(polyglue_lists_call_store_names(owner, (polyglue_lists_list_string){items, 2}, &result, NULL) == POLYGLUE_OK);
    data[0] = 0xff;
    CHECK(polyglue_list_read(result, POLYGLUE_LIST_UTF8, check_items, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&result);
    CHECK(polyglue_lists_call_store_names(owner, (polyglue_lists_list_string){items, 2}, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(result));
}

void check_c_list_capture(polyglue_token context, polyglue_token owner) {
    uint8_t label = 'x';
    uint8_t text[] = {'a', 0, 'b'};
    polyglue_bytes_view items[] = {{text, 3}, {NULL, 0}};
    polyglue_token operation = {0};
    CHECK(polyglue_lists_call_store_later(context, owner, (polyglue_bytes_view){&label, 1}, (polyglue_lists_list_string){items, 2}, &operation) == POLYGLUE_OK);
    label = 0;
    text[0] = 'q';
    items[0] = (polyglue_bytes_view){0};
    complete_c_list_call();
    polyglue_token result = {0};
    CHECK(polyglue_lists_async_store_later_take(operation, &result) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_list_read(result, POLYGLUE_LIST_UTF8, check_items, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&result);
}

static polyglue_status POLYGLUE_CALL check_bits(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 3 && values[0] == 1 && values[1] == 0 && values[2] == 1);
    return POLYGLUE_OK;
}

void check_c_scalar_lists(polyglue_token context, polyglue_token owner) {
    uint8_t values[] = {1, 0, 1};
    polyglue_token operation = {0};
    CHECK(polyglue_lists_call_store_bits(context, owner, (polyglue_lists_list_bool){values, 3}, &operation) == POLYGLUE_OK);
    values[0] = 2;
    polyglue_token output = {0};
    CHECK(polyglue_lists_async_store_bits_take(operation, &output) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_array_read(output, POLYGLUE_LIST_BOOL, check_bits, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(output, POLYGLUE_SCALAR_BOOL, check_bits, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    polyglue_value_clear(&output);
    operation = (polyglue_token){0};
    CHECK(polyglue_lists_call_store_bits(context, owner, (polyglue_lists_list_bool){values, 3}, &operation) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(operation));
}
