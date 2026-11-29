#include <stdio.h>

#include "polyglue-native.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); abort(); } } while (0)

typedef struct message_work {
    pg_token completion;
    pg_token execution;
    pg_async_example_value_message input;
} message_work;

static pg_status PG_CALL echo(void* cookie, pg_token completion, pg_token execution, pg_async_example_value_message input) {
    message_work* work = cookie;
    work->completion = completion;
    work->execution = execution;
    work->input = input;
    return PG_OK;
}

static void finish(pg_token completion, pg_token execution) {
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
}

static pg_status PG_CALL text(void* cookie, pg_token completion, pg_token execution, pg_bytes_view input) {
    (void)cookie;
    CHECK(pg_async_example_async_messages_text_complete(completion, input) == PG_OK);
    finish(completion, execution);
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status PG_CALL compare_bytes(void* cookie, pg_bytes_view view) {
    const pg_bytes_view* expected = cookie;
    CHECK(view.size == expected->size);
    CHECK(view.size == 0 || memcmp(view.data, expected->data, (size_t)view.size) == 0);
    return PG_OK;
}

static pg_status PG_CALL cancel_during_delivery(void* cookie, pg_token scope, pg_async_example_value_message value) {
    const pg_token operation = *(const pg_token*)cookie;
    pg_token copy = {0};
    CHECK(pg_value_copy(scope, PG_VALUE_BYTES, value.data, &copy) == PG_OK);
    CHECK(pg_async_cancel(operation) == PG_OK);
    CHECK(pg_value_release(copy) == PG_OK);
    return PG_OK;
}

int main(void) {
    const pg_async_example_interface_messages_table table = {{PG_ABI_VERSION, sizeof(table)}, echo, text};
    message_work work = {0};
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_async_example_interface_messages_bind(context, &table, &work, destroy, &owner) == PG_OK);

    uint8_t input_text[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    uint8_t input_bytes[] = {0xff, 0, 0x80};
    uint8_t result_bytes[] = {1, 2, 3};
    const pg_async_example_value_message input = {{{input_text, sizeof(input_text)}}, {input_bytes, sizeof(input_bytes)}};
    pg_token operation = {0};
    CHECK(pg_async_example_call_messages_echo(context, owner, input, &operation) == PG_OK);
    polyglue_owned_pg_async_example_value_message result = {0};
    CHECK(pg_async_example_async_messages_echo_take(operation, &result) == PG_NOT_READY);
    input_text[0] = 0xff;
    input_bytes[0] = 0;
    CHECK(work.input.text.value.data[0] == 0xc3 && work.input.data.data[0] == 0xff);

    pg_async_example_value_message produced = work.input;
    produced.data = (pg_bytes_view){result_bytes, sizeof(result_bytes)};
    CHECK(pg_async_example_async_messages_echo_complete(work.completion, produced) == PG_OK);
    result_bytes[0] = 0;
    finish(work.completion, work.execution);
    CHECK(pg_async_example_async_messages_echo_take(operation, &result) == PG_OK);
    CHECK(pg_async_example_async_messages_echo_take(operation, &result) == PG_INVALID_ARGUMENT);
    uint8_t expected_text[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    uint8_t expected_bytes[] = {1, 2, 3};
    pg_bytes_view expected = {expected_text, sizeof(expected_text)};
    CHECK(pg_value_read(result.text.value, PG_VALUE_UTF8, compare_bytes, &expected) == PG_OK);
    expected = (pg_bytes_view){expected_bytes, sizeof(expected_bytes)};
    CHECK(pg_value_read(result.data, PG_VALUE_BYTES, compare_bytes, &expected) == PG_OK);
    polyglue_owned_pg_async_example_value_message_clear(&result);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_messages_echo(context, owner, input, &operation) == PG_INVALID_ARGUMENT);
    input_text[0] = 0xc3;
    CHECK(pg_async_example_call_messages_echo(context, owner, input, &operation) == PG_OK);
    input_text[0] = 0xff;
    CHECK(pg_async_example_async_messages_echo_complete(work.completion, input) == PG_INVALID_DESCRIPTOR);
    finish(work.completion, work.execution);
    CHECK(pg_async_example_async_messages_echo_take(operation, &result) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    input_text[0] = 0xc3;
    CHECK(pg_async_example_call_messages_echo(context, owner, input, &operation) == PG_OK);
    CHECK(pg_async_example_async_messages_echo_complete(work.completion, work.input) == PG_OK);
    finish(work.completion, work.execution);
    CHECK(polyglue_private_pg_async_example_async_messages_echo_deliver(operation, cancel_during_delivery, &operation) == PG_CANCELLED);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_messages_text(context, owner, (pg_bytes_view){0}, &operation) == PG_OK);
    pg_token empty = {0};
    CHECK(pg_async_example_async_messages_text_take(operation, &empty) == PG_OK);
    expected = (pg_bytes_view){0};
    CHECK(pg_value_read(empty, PG_VALUE_UTF8, compare_bytes, &expected) == PG_OK);
    pg_value_clear(&empty);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}
