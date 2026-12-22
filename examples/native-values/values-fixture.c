#include "values-fixture.h"

#include <string.h>

static polyglue_status POLYGLUE_CALL echo(void* cookie, messages_letter input, messages_store_echo_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    value_fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->original) {
        REQUIRE(input.payload.data != fixture->original);
        fixture->original[0] = 0;
    }

    if (fixture->availability == 1) {
        const uint8_t invalid[] = {0xed, 0xa0, 0x80};
        input.envelope.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
        REQUIRE(submit(resultCookie, input) == POLYGLUE_INVALID_DESCRIPTOR);
        return POLYGLUE_OK;
    }

    if (fixture->availability == 2) {
        return POLYGLUE_OK;
    }

    if (fixture->availability == 3) {
        REQUIRE(submit(resultCookie, input) == POLYGLUE_OK);
        REQUIRE(submit(resultCookie, input) == POLYGLUE_INVALID_DESCRIPTOR);
        return POLYGLUE_OK;
    }

    if (fixture->availability == 4) {
        REQUIRE(submit(resultCookie, input) == POLYGLUE_OK);
        return POLYGLUE_PROVIDER_FAILED;
    }

    return submit(resultCookie, input);
}

static polyglue_status POLYGLUE_CALL text(void* cookie, polyglue_bytes_view input, messages_store_text_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, input);
}

static polyglue_status POLYGLUE_CALL binary(void* cookie, polyglue_bytes_view input, messages_store_binary_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, input);
}

static polyglue_status POLYGLUE_CALL length(void* cookie, polyglue_bytes_view input, uint64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = input.size;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    value_fixture* fixture = cookie;
    ++fixture->destructions;
}

polyglue_status bind_c_store(polyglue_token context, value_fixture* fixture, polyglue_token* owner) {
    static const messages_store_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(messages_store_table)},
        echo,
        text,
        binary,
        length,
    };
    return messages_store_bind(context, &table, fixture, destroy, owner);
}

static polyglue_status POLYGLUE_CALL check_view(void* cookie, polyglue_bytes_view view) {
    const polyglue_bytes_view* expected = cookie;
    REQUIRE(view.size == expected->size);
    REQUIRE(view.size == 0 || memcmp(view.data, expected->data, (size_t)view.size) == 0);
    return POLYGLUE_OK;
}

void check_bytes(polyglue_token owner, polyglue_value_kind kind, polyglue_bytes_view expected) {
    REQUIRE(polyglue_value_read(owner, kind, check_view, &expected, NULL) == POLYGLUE_OK);
}

void check_c_values(polyglue_token owner) {
    const uint8_t utf8[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    const uint8_t binary[] = {0xff, 0, 0x80};
    const polyglue_bytes_view textView = {utf8, sizeof(utf8)};
    const polyglue_bytes_view binaryView = {binary, sizeof(binary)};
    const messages_letter letter = {binaryView, {textView, 1}};
    const polyglue_bytes_view empty = {NULL, 0};
    messages_letter_owned result = {0};
    polyglue_token text = POLYGLUE_TOKEN_INIT;
    polyglue_token bytes = POLYGLUE_TOKEN_INIT;
    uint64_t length = 0;

    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_OK);
    REQUIRE(result.envelope.active == 1);
    check_bytes(result.payload, POLYGLUE_VALUE_BYTES, binaryView);
    check_bytes(result.envelope.text, POLYGLUE_VALUE_UTF8, textView);
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    messages_letter_owned_clear(&result);
    messages_letter_owned_clear(&result);

    REQUIRE(messages_store_text(owner, textView, &text, NULL) == POLYGLUE_OK);
    check_bytes(text, POLYGLUE_VALUE_UTF8, textView);
    polyglue_value_clear(&text);
    REQUIRE(messages_store_text(owner, empty, &text, NULL) == POLYGLUE_OK);
    check_bytes(text, POLYGLUE_VALUE_UTF8, empty);
    polyglue_value_clear(&text);

    REQUIRE(messages_store_binary(owner, binaryView, &bytes, NULL) == POLYGLUE_OK);
    check_bytes(bytes, POLYGLUE_VALUE_BYTES, binaryView);
    polyglue_value_clear(&bytes);
    REQUIRE(messages_store_binary(owner, empty, &bytes, NULL) == POLYGLUE_OK);
    check_bytes(bytes, POLYGLUE_VALUE_BYTES, empty);
    polyglue_value_clear(&bytes);

    REQUIRE(messages_store_length(owner, textView, &length, NULL) == POLYGLUE_OK);
    REQUIRE(length == sizeof(utf8));
}
