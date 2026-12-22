#include "values-fixture.h"

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    value_fixture fixture = {0};
    REQUIRE(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    REQUIRE(bind_c_store(context, &fixture, &owner) == POLYGLUE_OK);
    check_c_values(owner);

    uint8_t bytes[] = {0xff, 0, 0x80};
    const uint8_t expected[] = {0xff, 0, 0x80};
    const uint8_t invalid[] = {0xc0, 0x80};
    const polyglue_bytes_view empty = {NULL, 0};
    messages_letter letter = {{bytes, sizeof(bytes)}, {empty, 1}};
    messages_letter_owned result = {0};

    fixture.original = bytes;
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_OK);
    REQUIRE(bytes[0] == 0);
    check_bytes(result.payload, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){expected, sizeof(expected)});
    messages_letter_owned_clear(&result);
    fixture.original = NULL;

    const unsigned calls = fixture.calls;
    letter.envelope.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    letter.envelope.text = empty;
    letter.envelope.active = 2;
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    letter.envelope.active = 1;
    letter.payload.size = POLYGLUE_DEFAULT_MAX_VALUE_BYTES + 1;
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    letter.payload.size = sizeof(bytes);
    REQUIRE(fixture.calls == calls);

    for (int availability = 1; availability <= 4; ++availability) {
        fixture.availability = availability;
        const polyglue_status status = availability == 4 ? POLYGLUE_PROVIDER_FAILED : POLYGLUE_INVALID_DESCRIPTOR;
        REQUIRE(messages_store_echo(owner, letter, &result, NULL) == status);
        REQUIRE(polyglue_value_is_empty(result.payload));
        REQUIRE(polyglue_value_is_empty(result.envelope.text));
    }

    fixture.availability = 0;
    REQUIRE(messages_store_echo(owner, letter, &result, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    REQUIRE(fixture.destructions == 1);
    REQUIRE(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    REQUIRE(polyglue_context_release(context, NULL) == POLYGLUE_DRAIN_PENDING);
    check_bytes(result.envelope.text, POLYGLUE_VALUE_UTF8, empty);
    messages_letter_owned_clear(&result);
    REQUIRE(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}
