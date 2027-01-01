#include <async-example/message.h>
#include <async-example/messages.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct message_work {
    polyglue_completion completion;
    async_example_message input;
} message_work;

static polyglue_status echo(void* cookie, async_example_message input, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    *(message_work*)cookie = (message_work){completion, input};
    return POLYGLUE_OK;
}

static polyglue_status text(void* cookie, polyglue_bytes_view input, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    CHECK(polyglue_async_complete(completion, &input, sizeof(input), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

static int same(polyglue_bytes_view view, const void* bytes, size_t size) {
    return view.size == size && (size == 0 || memcmp(view.data, bytes, size) == 0);
}

int main(void) {
    static const async_example_messages_table table = {echo, text};
    static const uint8_t expectedText[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    static const uint8_t expectedBytes[] = {1, 2, 3};
    message_work work = {0};
    polyglue_token messages = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_messages_implement(&table, &work, NULL, NULL, &messages, NULL) == POLYGLUE_OK);

    uint8_t inputText[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    uint8_t inputBytes[] = {0xff, 0, 0x80};
    uint8_t resultBytes[] = {1, 2, 3};
    const async_example_message input = {{{inputText, sizeof(inputText)}}, {inputBytes, sizeof(inputBytes)}};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    async_example_message result;
    CHECK(async_example_messages_echo(messages, input, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_NOT_READY);
    inputText[0] = 0xff;
    inputBytes[0] = 0;
    CHECK(work.input.text.value.data[0] == 0xc3 && work.input.data.data[0] == 0xff);

    async_example_message produced = work.input;
    produced.data = (polyglue_bytes_view){resultBytes, sizeof(resultBytes)};
    CHECK(polyglue_async_complete(work.completion, &produced, sizeof(produced), NULL) == POLYGLUE_OK);
    resultBytes[0] = 0;
    CHECK(polyglue_async_end(work.completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK);
    CHECK(same(result.text.value, expectedText, sizeof(expectedText)) && same(result.data, expectedBytes, sizeof(expectedBytes)));
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    // Text that is not UTF-8 is refused before the call, and as a result.
    operation = (polyglue_token){0};
    CHECK(async_example_messages_echo(messages, input, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT);
    inputText[0] = 0xc3;
    CHECK(async_example_messages_echo(messages, input, &operation, NULL) == POLYGLUE_OK);
    inputText[0] = 0xff;
    CHECK(polyglue_async_complete(work.completion, &input, sizeof(input), NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_end(work.completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    polyglue_bytes_view empty = {expectedText, 1};
    CHECK(async_example_messages_text(messages, (polyglue_bytes_view){0}, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &empty, sizeof(empty), &owner, NULL) == POLYGLUE_OK && empty.size == 0);
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(messages, NULL) == POLYGLUE_OK);
    return 0;
}
