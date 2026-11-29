#include "values-fixture.h"

#include <string.h>

static pg_status PG_CALL echo(void* cookie, pg_messages_value_packet input, polyglue_submit_pg_messages_call_store_echo submit, void* result_cookie) {
    value_fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->original) {
        REQUIRE(input.payload.data != fixture->original);
        fixture->original[0] = 0;
    }

    if (fixture->mode == 1) {
        const uint8_t invalid[] = {0xed, 0xa0, 0x80};
        input.header.text = (pg_bytes_view){invalid, sizeof(invalid)};
        REQUIRE(submit(result_cookie, input) == PG_INVALID_DESCRIPTOR);
        return PG_OK;
    }

    if (fixture->mode == 2) {
        return PG_OK;
    }

    if (fixture->mode == 3) {
        REQUIRE(submit(result_cookie, input) == PG_OK);
        REQUIRE(submit(result_cookie, input) == PG_INVALID_DESCRIPTOR);
        return PG_OK;
    }

    if (fixture->mode == 4) {
        REQUIRE(submit(result_cookie, input) == PG_OK);
        return PG_PROVIDER_FAILED;
    }

    return submit(result_cookie, input);
}

static pg_status PG_CALL text(void* cookie, pg_bytes_view input, polyglue_submit_pg_messages_call_store_text submit, void* result_cookie) {
    (void)cookie;
    return submit(result_cookie, input);
}

static pg_status PG_CALL binary(void* cookie, pg_bytes_view input, polyglue_submit_pg_messages_call_store_binary submit, void* result_cookie) {
    (void)cookie;
    return submit(result_cookie, input);
}

static pg_status PG_CALL length(void* cookie, pg_bytes_view input, uint64_t* result) {
    (void)cookie;
    *result = input.size;
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    value_fixture* fixture = cookie;
    ++fixture->destructions;
}

pg_status bind_c_store(pg_token context, value_fixture* fixture, pg_token* owner) {
    static const pg_messages_interface_store_table table = {
        {PG_ABI_VERSION, sizeof(pg_messages_interface_store_table)},
        echo,
        text,
        binary,
        length,
    };
    return pg_messages_interface_store_bind(context, &table, fixture, destroy, owner);
}

static pg_status PG_CALL check_view(void* cookie, pg_bytes_view view) {
    const pg_bytes_view* expected = cookie;
    REQUIRE(view.size == expected->size);
    REQUIRE(view.size == 0 || memcmp(view.data, expected->data, (size_t)view.size) == 0);
    return PG_OK;
}

void check_bytes(pg_token owner, pg_value_kind kind, pg_bytes_view expected) {
    REQUIRE(pg_value_read(owner, kind, check_view, &expected) == PG_OK);
}

void check_c_values(pg_token owner) {
    const uint8_t utf8[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    const uint8_t binary[] = {0xff, 0, 0x80};
    const pg_bytes_view text_view = {utf8, sizeof(utf8)};
    const pg_bytes_view binary_view = {binary, sizeof(binary)};
    const pg_messages_value_packet packet = {binary_view, {text_view, 1}};
    const pg_bytes_view empty = {NULL, 0};
    polyglue_owned_pg_messages_value_packet result = {0};
    pg_token text = {0};
    pg_token bytes = {0};
    uint64_t length = 0;

    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_OK);
    REQUIRE(result.header.active == 1);
    check_bytes(result.payload, PG_VALUE_BYTES, binary_view);
    check_bytes(result.header.text, PG_VALUE_UTF8, text_view);
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_INVALID_ARGUMENT);
    polyglue_owned_pg_messages_value_packet_clear(&result);
    polyglue_owned_pg_messages_value_packet_clear(&result);

    REQUIRE(pg_messages_call_store_text(owner, text_view, &text) == PG_OK);
    check_bytes(text, PG_VALUE_UTF8, text_view);
    pg_value_clear(&text);
    REQUIRE(pg_messages_call_store_text(owner, empty, &text) == PG_OK);
    check_bytes(text, PG_VALUE_UTF8, empty);
    pg_value_clear(&text);

    REQUIRE(pg_messages_call_store_binary(owner, binary_view, &bytes) == PG_OK);
    check_bytes(bytes, PG_VALUE_BYTES, binary_view);
    pg_value_clear(&bytes);
    REQUIRE(pg_messages_call_store_binary(owner, empty, &bytes) == PG_OK);
    check_bytes(bytes, PG_VALUE_BYTES, empty);
    pg_value_clear(&bytes);

    REQUIRE(pg_messages_call_store_length(owner, text_view, &length) == PG_OK);
    REQUIRE(length == sizeof(utf8));
}
