#include <stdio.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct message_work {
    polyglue_token completion;
    polyglue_token execution;
    polyglue_async_example_value_message input;
} message_work;

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_async_example_value_message input) {
    message_work* work = cookie;
    work->completion = completion;
    work->execution = execution;
    work->input = input;
    return POLYGLUE_OK;
}

static void finish(polyglue_token completion, polyglue_token execution) {
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL text(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view input) {
    (void)cookie;
    CHECK(polyglue_async_example_async_messages_text_complete(completion, input) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL compare_bytes(void* cookie, polyglue_bytes_view view) {
    const polyglue_bytes_view* expected = cookie;
    CHECK(view.size == expected->size);
    CHECK(view.size == 0 || memcmp(view.data, expected->data, (size_t)view.size) == 0);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL cancel_during_delivery(void* cookie, polyglue_token scope, polyglue_async_example_value_message value) {
    const polyglue_token operation = *(const polyglue_token*)cookie;
    polyglue_token copy = {0};
    CHECK(polyglue_value_copy(scope, POLYGLUE_VALUE_BYTES, value.data, &copy) == POLYGLUE_OK);
    CHECK(polyglue_async_cancel(operation) == POLYGLUE_OK);
    CHECK(polyglue_value_release(copy) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

int main(void) {
    const polyglue_async_example_interface_messages_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, text};
    message_work work = {0};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_async_example_interface_messages_bind(context, &table, &work, destroy, &owner) == POLYGLUE_OK);

    uint8_t inputText[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    uint8_t inputBytes[] = {0xff, 0, 0x80};
    uint8_t resultBytes[] = {1, 2, 3};
    const polyglue_async_example_value_message input = {{{inputText, sizeof(inputText)}}, {inputBytes, sizeof(inputBytes)}};
    polyglue_token operation = {0};
    CHECK(polyglue_async_example_call_messages_echo(context, owner, input, &operation) == POLYGLUE_OK);
    polyglue_owned_polyglue_async_example_value_message result = {0};
    CHECK(polyglue_async_example_async_messages_echo_take(operation, &result) == POLYGLUE_NOT_READY);
    inputText[0] = 0xff;
    inputBytes[0] = 0;
    CHECK(work.input.text.value.data[0] == 0xc3 && work.input.data.data[0] == 0xff);

    polyglue_async_example_value_message produced = work.input;
    produced.data = (polyglue_bytes_view){resultBytes, sizeof(resultBytes)};
    CHECK(polyglue_async_example_async_messages_echo_complete(work.completion, produced) == POLYGLUE_OK);
    resultBytes[0] = 0;
    finish(work.completion, work.execution);
    CHECK(polyglue_async_example_async_messages_echo_take(operation, &result) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_messages_echo_take(operation, &result) == POLYGLUE_INVALID_ARGUMENT);
    uint8_t expectedText[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    uint8_t expectedBytes[] = {1, 2, 3};
    polyglue_bytes_view expected = {expectedText, sizeof(expectedText)};
    CHECK(polyglue_value_read(result.text.value, POLYGLUE_VALUE_UTF8, compare_bytes, &expected) == POLYGLUE_OK);
    expected = (polyglue_bytes_view){expectedBytes, sizeof(expectedBytes)};
    CHECK(polyglue_value_read(result.data, POLYGLUE_VALUE_BYTES, compare_bytes, &expected) == POLYGLUE_OK);
    polyglue_owned_polyglue_async_example_value_message_clear(&result);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(polyglue_async_example_call_messages_echo(context, owner, input, &operation) == POLYGLUE_INVALID_ARGUMENT);
    inputText[0] = 0xc3;
    CHECK(polyglue_async_example_call_messages_echo(context, owner, input, &operation) == POLYGLUE_OK);
    inputText[0] = 0xff;
    CHECK(polyglue_async_example_async_messages_echo_complete(work.completion, input) == POLYGLUE_INVALID_DESCRIPTOR);
    finish(work.completion, work.execution);
    CHECK(polyglue_async_example_async_messages_echo_take(operation, &result) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    inputText[0] = 0xc3;
    CHECK(polyglue_async_example_call_messages_echo(context, owner, input, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_messages_echo_complete(work.completion, work.input) == POLYGLUE_OK);
    finish(work.completion, work.execution);
    CHECK(polyglue_private_polyglue_async_example_async_messages_echo_deliver(operation, cancel_during_delivery, &operation) == POLYGLUE_CANCELLED);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(polyglue_async_example_call_messages_text(context, owner, (polyglue_bytes_view){0}, &operation) == POLYGLUE_OK);
    polyglue_token empty = {0};
    CHECK(polyglue_async_example_async_messages_text_take(operation, &empty) == POLYGLUE_OK);
    expected = (polyglue_bytes_view){0};
    CHECK(polyglue_value_read(empty, POLYGLUE_VALUE_UTF8, compare_bytes, &expected) == POLYGLUE_OK);
    polyglue_value_clear(&empty);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}
