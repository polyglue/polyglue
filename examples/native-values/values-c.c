#include "values-fixture.h"

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};
    value_fixture fixture = {0};
    REQUIRE(pg_context_open(&context) == PG_OK);
    REQUIRE(bind_c_store(context, &fixture, &owner) == PG_OK);
    check_c_values(owner);

    uint8_t bytes[] = {0xff, 0, 0x80};
    const uint8_t expected[] = {0xff, 0, 0x80};
    const uint8_t invalid[] = {0xc0, 0x80};
    const pg_bytes_view empty = {NULL, 0};
    pg_messages_value_packet packet = {{bytes, sizeof(bytes)}, {empty, 1}};
    polyglue_owned_pg_messages_value_packet result = {0};

    fixture.original = bytes;
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_OK);
    REQUIRE(bytes[0] == 0);
    check_bytes(result.payload, PG_VALUE_BYTES, (pg_bytes_view){expected, sizeof(expected)});
    polyglue_owned_pg_messages_value_packet_clear(&result);
    fixture.original = NULL;

    const unsigned calls = fixture.calls;
    packet.header.text = (pg_bytes_view){invalid, sizeof(invalid)};
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_INVALID_ARGUMENT);
    packet.header.text = empty;
    packet.header.active = 2;
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_INVALID_ARGUMENT);
    packet.header.active = 1;
    packet.payload.size = PG_DEFAULT_MAX_VALUE_BYTES + 1;
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_RESOURCE_EXHAUSTED);
    packet.payload.size = sizeof(bytes);
    REQUIRE(fixture.calls == calls);

    for (int mode = 1; mode <= 4; ++mode) {
        fixture.mode = mode;
        const pg_status status = mode == 4 ? PG_PROVIDER_FAILED : PG_INVALID_DESCRIPTOR;
        REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == status);
        REQUIRE(pg_value_is_empty(result.payload));
        REQUIRE(pg_value_is_empty(result.header.text));
    }

    fixture.mode = 0;
    REQUIRE(pg_messages_call_store_echo(owner, packet, &result) == PG_OK);
    REQUIRE(pg_provider_release(owner) == PG_OK);
    REQUIRE(fixture.destructions == 1);
    REQUIRE(pg_context_close(context) == PG_DRAIN_PENDING);
    REQUIRE(pg_context_release(context) == PG_DRAIN_PENDING);
    check_bytes(result.header.text, PG_VALUE_UTF8, empty);
    polyglue_owned_pg_messages_value_packet_clear(&result);
    REQUIRE(pg_context_release(context) == PG_OK);
}
