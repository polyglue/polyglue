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

static pg_token pending_completion;
static pg_token pending_execution;
static pg_bytes_view pending_label;
static pg_lists_list_string pending_values;

static pg_status PG_CALL echo(void* cookie, pg_lists_value_envelope input, polyglue_submit_pg_lists_call_store_echo submit, void* output) {
    (void)cookie;
    return submit(output, input);
}

static pg_status PG_CALL names(void* cookie, pg_lists_list_string input, polyglue_submit_pg_lists_call_store_names submit, void* output) {
    (void)cookie;
    return submit(output, input);
}

static pg_status PG_CALL check(void* cookie, pg_lists_list_bytes input, polyglue_submit_pg_lists_call_store_check submit, void* output) {
    (void)cookie;

    if (input.count != 0) {
        return submit(output, pg_lists_result_11_list_string_list_bytes_failure(input));
    }

    const pg_bytes_view accepted = {(const uint8_t*)"ok", 2};
    return submit(output, pg_lists_result_11_list_string_list_bytes_success((pg_lists_list_string){&accepted, 1}));
}

static pg_status PG_CALL later(void* cookie, pg_token completion, pg_token execution, pg_bytes_view label, pg_lists_list_string values) {
    (void)cookie;
    CHECK(pg_value_is_empty(pending_execution));
    pending_completion = completion;
    pending_execution = execution;
    pending_label = label;
    pending_values = values;
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status PG_CALL scalars(void* cookie, pg_lists_value_scalars input, polyglue_submit_pg_lists_call_store_scalars submit, void* output) {
    (void)cookie;
    return submit(output, input);
}

static pg_status PG_CALL bits(void* cookie, pg_token completion, pg_token execution, pg_lists_list_bool input) {
    (void)cookie;
    CHECK(pg_lists_async_store_bits_complete(completion, input) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

pg_status bind_c_list_store(pg_token context, pg_token* owner) {
    static const pg_lists_interface_store_table table = {{PG_ABI_VERSION, sizeof(table)}, echo, names, check, later, scalars, bits};
    return pg_lists_interface_store_bind(context, &table, NULL, destroy, owner);
}

void complete_c_list_call(void) {
    CHECK(pending_label.size == 1 && pending_label.data[0] == 'x');
    CHECK(pending_values.count == 2 && (uintptr_t)pending_values.elements % _Alignof(pg_bytes_view) == 0);
    CHECK(pending_values.elements[0].size == 3 && memcmp(pending_values.elements[0].data, "a\0b", 3) == 0);
    CHECK(pending_values.elements[1].size == 0);
    CHECK(pg_lists_async_store_later_complete(pending_completion, pending_values) == PG_OK);
    CHECK(pg_async_execution_end(pending_execution) == PG_OK);
    CHECK(pg_async_execution_release(pending_execution) == PG_OK);
    CHECK(pg_async_completion_release(pending_completion) == PG_OK);
    pending_completion = (pg_token){0};
    pending_execution = (pg_token){0};
}

static pg_status PG_CALL check_items(void* cookie, const pg_list_access* list) {
    (void)cookie;
    CHECK(pg_list_count(list) == 2);
    pg_bytes_view item = {0};
    CHECK(pg_list_get(list, 0, &item) == PG_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    CHECK(pg_list_get(list, 1, &item) == PG_OK && item.size == 0);
    return PG_OK;
}

void check_c_list_consumer(pg_token owner) {
    uint8_t data[] = {'a', 0, 'b'};
    pg_bytes_view items[] = {{data, 3}, {NULL, 0}};
    pg_token result = {0};
    CHECK(pg_lists_call_store_names(owner, (pg_lists_list_string){items, 2}, &result) == PG_OK);
    data[0] = 0xff;
    CHECK(pg_list_read(result, PG_LIST_UTF8, check_items, NULL) == PG_OK);
    pg_value_clear(&result);
    CHECK(pg_lists_call_store_names(owner, (pg_lists_list_string){items, 2}, &result) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(result));
}

void check_c_list_capture(pg_token context, pg_token owner) {
    uint8_t label = 'x';
    uint8_t text[] = {'a', 0, 'b'};
    pg_bytes_view items[] = {{text, 3}, {NULL, 0}};
    pg_token operation = {0};
    CHECK(pg_lists_call_store_later(context, owner, (pg_bytes_view){&label, 1}, (pg_lists_list_string){items, 2}, &operation) == PG_OK);
    label = 0;
    text[0] = 'q';
    items[0] = (pg_bytes_view){0};
    complete_c_list_call();
    pg_token result = {0};
    CHECK(pg_lists_async_store_later_take(operation, &result) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_list_read(result, PG_LIST_UTF8, check_items, NULL) == PG_OK);
    pg_value_clear(&result);
}

static pg_status PG_CALL check_bits(void* cookie, pg_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 3 && values[0] == 1 && values[1] == 0 && values[2] == 1);
    return PG_OK;
}

void check_c_scalar_lists(pg_token context, pg_token owner) {
    uint8_t values[] = {1, 0, 1};
    pg_token operation = {0};
    CHECK(pg_lists_call_store_bits(context, owner, (pg_lists_list_bool){values, 3}, &operation) == PG_OK);
    values[0] = 2;
    pg_token output = {0};
    CHECK(pg_lists_async_store_bits_take(operation, &output) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_array_read(output, PG_LIST_BOOL, check_bits, NULL) == PG_OK);
    CHECK(pg_array_read(output, PG_SCALAR_BOOL, check_bits, NULL) == PG_INVALID_DESCRIPTOR);
    pg_value_clear(&output);
    operation = (pg_token){0};
    CHECK(pg_lists_call_store_bits(context, owner, (pg_lists_list_bool){values, 3}, &operation) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(operation));
}
