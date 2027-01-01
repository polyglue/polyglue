#include "values-fixture.h"

#include <messages/letter.h>
#include <messages/store.h>
#include <string.h>

static polyglue_status echo(void* cookie, messages_letter input, polyglue_reply* reply, polyglue_error_details** details) {
    static const uint8_t invalid[] = {0xed, 0xa0, 0x80};
    value_fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->original) {
        REQUIRE(input.payload.data != fixture->original);
        fixture->original[0] = 0;
    }

    switch (fixture->availability) {
        case 1:
            input.envelope.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
            REQUIRE(polyglue_submit(reply, &input, sizeof(input), details) == POLYGLUE_INVALID_DESCRIPTOR);
            return POLYGLUE_OK;
        case 2:
            return POLYGLUE_OK;
        case 3:
            REQUIRE(polyglue_submit(reply, &input, sizeof(input), details) == POLYGLUE_OK);
            break;
        case 4:
            REQUIRE(polyglue_submit(reply, &input, sizeof(input), details) == POLYGLUE_OK);
            return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("The store is closed"), details);
        default:
            break;
    }

    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status text(void* cookie, polyglue_bytes_view input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status binary(void* cookie, polyglue_bytes_view input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status length(void* cookie, polyglue_bytes_view input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input.size, sizeof(input.size), details);
}

static void destroy(void* cookie) {
    value_fixture* fixture = cookie;
    ++fixture->destructions;
}

polyglue_status bind_c_store(value_fixture* fixture, polyglue_token* store) {
    static const messages_store_table table = {echo, text, binary, length};
    return messages_store_implement(&table, fixture, destroy, NULL, store, NULL);
}

void check_bytes(polyglue_bytes_view value, polyglue_bytes_view expected) {
    REQUIRE(value.size == expected.size);
    REQUIRE(value.size == 0 || memcmp(value.data, expected.data, (size_t)value.size) == 0);
}

void check_c_values(polyglue_token store) {
    static const uint8_t utf8[] = {0xc3, 0xa9, 0, 0xf0, 0x9f, 0x92, 0xa1};
    static const uint8_t binary[] = {0xff, 0, 0x80};
    const polyglue_bytes_view textView = {utf8, sizeof(utf8)};
    const polyglue_bytes_view binaryView = {binary, sizeof(binary)};
    const polyglue_bytes_view empty = {NULL, 0};
    const messages_letter letter = {binaryView, {textView, 1}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    messages_letter result;
    polyglue_bytes_view answer;
    uint64_t length = 0;

    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_OK);
    REQUIRE(result.envelope.active == 1);
    check_bytes(result.payload, binaryView);
    check_bytes(result.envelope.text, textView);
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_value_clear(&owner);
    polyglue_value_clear(&owner);

    REQUIRE(messages_store_text(store, textView, &answer, &owner, NULL) == POLYGLUE_OK);
    check_bytes(answer, textView);
    polyglue_value_clear(&owner);
    REQUIRE(messages_store_text(store, empty, &answer, &owner, NULL) == POLYGLUE_OK);
    check_bytes(answer, empty);
    polyglue_value_clear(&owner);

    REQUIRE(messages_store_binary(store, binaryView, &answer, &owner, NULL) == POLYGLUE_OK);
    check_bytes(answer, binaryView);
    polyglue_value_clear(&owner);
    REQUIRE(messages_store_binary(store, empty, &answer, &owner, NULL) == POLYGLUE_OK);
    check_bytes(answer, empty);
    polyglue_value_clear(&owner);

    REQUIRE(messages_store_length(store, textView, &length, NULL) == POLYGLUE_OK);
    REQUIRE(length == sizeof(utf8));
}
