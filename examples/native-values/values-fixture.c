#include "values-fixture.h"

#include <string.h>

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_messages_value_packet input, polyglue_submit_polyglue_messages_call_store_echo submit, void* result_cookie) {
    value_fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->original) {
        REQUIRE(input.payload.data != fixture->original);
        fixture->original[0] = 0;
    }

    if (fixture->mode == 1) {
        const uint8_t invalid[] = {0xed, 0xa0, 0x80};
        input.header.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
        REQUIRE(submit(result_cookie, input) == POLYGLUE_INVALID_DESCRIPTOR);
        return POLYGLUE_OK;
    }

    if (fixture->mode == 2) {
        return POLYGLUE_OK;
    }

    if (fixture->mode == 3) {
        REQUIRE(submit(result_cookie, input) == POLYGLUE_OK);
        REQUIRE(submit(result_cookie, input) == POLYGLUE_INVALID_DESCRIPTOR);
        return POLYGLUE_OK;
    }

    if (fixture->mode == 4) {
        REQUIRE(submit(result_cookie, input) == POLYGLUE_OK);
        return POLYGLUE_PROVIDER_FAILED;
    }

    return submit(result_cookie, input);
}

static polyglue_status POLYGLUE_CALL text(void* cookie, polyglue_bytes_view input, polyglue_submit_polyglue_messages_call_store_text submit, void* result_cookie) {
    (void)cookie;
    return submit(result_cookie, input);
}

static polyglue_status POLYGLUE_CALL binary(void* cookie, polyglue_bytes_view input, polyglue_submit_polyglue_messages_call_store_binary submit, void* result_cookie) {
    (void)cookie;
    return submit(result_cookie, input);
}

static polyglue_status POLYGLUE_CALL length(void* cookie, polyglue_bytes_view input, uint64_t* result) {
    (void)cookie;
    *result = input.size;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    value_fixture* fixture = cookie;
    ++fixture->destructions;
}

polyglue_status bind_c_store(polyglue_token context, value_fixture* fixture, polyglue_token* owner) {
    static const polyglue_messages_interface_store_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(polyglue_messages_interface_store_table)},
        echo,
        text,
        binary,
        length,
    };
    return polyglue_messages_interface_store_bind(context, &table, fixture, destroy, owner);
}

static polyglue_status POLYGLUE_CALL check_view(void* cookie, polyglue_bytes_view view) {
    const polyglue_bytes_view* expected = cookie;
    REQUIRE(view.size == expected->size);
    REQUIRE(view.size == 0 || memcmp(view.data, expected->data, (size_t)view.size) == 0);
    return POLYGLUE_OK;
}

void check_bytes(polyglue_token owner, polyglue_value_kind kind, polyglue_bytes_view expected) {
    REQUIRE(polyglue_value_read(owner, kind, check_view, &expected) == POLYGLUE_OK);
}

void check_c_values(polyglue_token owner) {
    const uint8_t utf8[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    const uint8_t binary[] = {0xff, 0, 0x80};
    const polyglue_bytes_view text_view = {utf8, sizeof(utf8)};
    const polyglue_bytes_view binary_view = {binary, sizeof(binary)};
    const polyglue_messages_value_packet packet = {binary_view, {text_view, 1}};
    const polyglue_bytes_view empty = {NULL, 0};
    polyglue_owned_polyglue_messages_value_packet result = {0};
    polyglue_token text = {0};
    polyglue_token bytes = {0};
    uint64_t length = 0;

    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result) == POLYGLUE_OK);
    REQUIRE(result.header.active == 1);
    check_bytes(result.payload, POLYGLUE_VALUE_BYTES, binary_view);
    check_bytes(result.header.text, POLYGLUE_VALUE_UTF8, text_view);
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_owned_polyglue_messages_value_packet_clear(&result);
    polyglue_owned_polyglue_messages_value_packet_clear(&result);

    REQUIRE(polyglue_messages_call_store_text(owner, text_view, &text) == POLYGLUE_OK);
    check_bytes(text, POLYGLUE_VALUE_UTF8, text_view);
    polyglue_value_clear(&text);
    REQUIRE(polyglue_messages_call_store_text(owner, empty, &text) == POLYGLUE_OK);
    check_bytes(text, POLYGLUE_VALUE_UTF8, empty);
    polyglue_value_clear(&text);

    REQUIRE(polyglue_messages_call_store_binary(owner, binary_view, &bytes) == POLYGLUE_OK);
    check_bytes(bytes, POLYGLUE_VALUE_BYTES, binary_view);
    polyglue_value_clear(&bytes);
    REQUIRE(polyglue_messages_call_store_binary(owner, empty, &bytes) == POLYGLUE_OK);
    check_bytes(bytes, POLYGLUE_VALUE_BYTES, empty);
    polyglue_value_clear(&bytes);

    REQUIRE(polyglue_messages_call_store_length(owner, text_view, &length) == POLYGLUE_OK);
    REQUIRE(length == sizeof(utf8));
}
