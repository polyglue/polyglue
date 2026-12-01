#include "values-fixture.h"

int main(void) {
    polyglue_token context = {0};
    polyglue_token owner = {0};
    value_fixture fixture = {0};
    REQUIRE(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    REQUIRE(bind_c_store(context, &fixture, &owner) == POLYGLUE_OK);
    check_c_values(owner);

    uint8_t bytes[] = {0xff, 0, 0x80};
    const uint8_t expected[] = {0xff, 0, 0x80};
    const uint8_t invalid[] = {0xc0, 0x80};
    const polyglue_bytes_view empty = {NULL, 0};
    polyglue_messages_value_packet packet = {{bytes, sizeof(bytes)}, {empty, 1}};
    polyglue_owned_polyglue_messages_value_packet result = {0};

    fixture.original = bytes;
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == POLYGLUE_OK);
    REQUIRE(bytes[0] == 0);
    check_bytes(result.payload, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){expected, sizeof(expected)});
    polyglue_owned_polyglue_messages_value_packet_clear(&result);
    fixture.original = NULL;

    const unsigned calls = fixture.calls;
    packet.header.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    packet.header.text = empty;
    packet.header.active = 2;
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    packet.header.active = 1;
    packet.payload.size = POLYGLUE_DEFAULT_MAX_VALUE_BYTES + 1;
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    packet.payload.size = sizeof(bytes);
    REQUIRE(fixture.calls == calls);

    for (int mode = 1; mode <= 4; ++mode) {
        fixture.mode = mode;
        const polyglue_status status = mode == 4 ? POLYGLUE_PROVIDER_FAILED : POLYGLUE_INVALID_DESCRIPTOR;
        REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == status);
        REQUIRE(polyglue_value_is_empty(result.payload));
        REQUIRE(polyglue_value_is_empty(result.header.text));
    }

    fixture.mode = 0;
    REQUIRE(polyglue_messages_call_store_echo(owner, packet, &result, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(owner) == POLYGLUE_OK);
    REQUIRE(fixture.destructions == 1);
    REQUIRE(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    REQUIRE(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING);
    check_bytes(result.header.text, POLYGLUE_VALUE_UTF8, empty);
    polyglue_owned_polyglue_messages_value_packet_clear(&result);
    REQUIRE(polyglue_context_release(context) == POLYGLUE_OK);
}
