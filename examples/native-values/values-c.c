#include <messages/letter.h>
#include <messages/store.h>

#include "values-fixture.h"

int main(void) {
    polyglue_token store = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    value_fixture fixture = {0};
    REQUIRE(bind_c_store(&fixture, &store) == POLYGLUE_OK);
    check_c_values(store);

    /* The stack of a 32-bit process can end at the top of the address space, where the oversized view below would wrap around. */
    static uint8_t bytes[] = {0xff, 0, 0x80};
    static const uint8_t expected[] = {0xff, 0, 0x80};
    static const uint8_t invalid[] = {0xc0, 0x80};
    const polyglue_bytes_view empty = {NULL, 0};
    messages_letter letter = {{bytes, sizeof(bytes)}, {empty, 1}};
    messages_letter result;

    /* The store changes the bytes of its caller, and the copy that the call made keeps them. */
    fixture.original = bytes;
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_OK);
    REQUIRE(bytes[0] == 0);
    check_bytes(result.payload, (polyglue_bytes_view){expected, sizeof(expected)});
    polyglue_value_clear(&owner);
    fixture.original = NULL;

    /* A wrong argument never reaches the store. */
    const unsigned calls = fixture.calls;
    letter.envelope.text = (polyglue_bytes_view){invalid, sizeof(invalid)};
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    letter.envelope.text = empty;
    letter.envelope.active = 2;
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    letter.envelope.active = 1;
    letter.payload.size = POLYGLUE_DEFAULT_MAX_VALUE_BYTES + 1;
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    letter.payload.size = sizeof(bytes);
    REQUIRE(fixture.calls == calls);

    /* A store that answers with a wrong text, with nothing, twice or with a failure gives its caller no result. */
    static const polyglue_status statuses[] = {POLYGLUE_INVALID_DESCRIPTOR, POLYGLUE_INVALID_DESCRIPTOR, POLYGLUE_INVALID_STATE, POLYGLUE_PROVIDER_FAILED};

    for (int availability = 1; availability <= 4; ++availability) {
        fixture.availability = availability;
        REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == statuses[availability - 1]);
        REQUIRE(polyglue_value_is_empty(owner));
    }

    /* A result outlives the store that gave it. */
    fixture.availability = 0;
    REQUIRE(messages_store_echo(store, letter, &result, &owner, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(store, NULL) == POLYGLUE_OK);
    REQUIRE(fixture.destructions == 1);
    check_bytes(result.payload, (polyglue_bytes_view){bytes, sizeof(bytes)});
    check_bytes(result.envelope.text, empty);
    polyglue_value_clear(&owner);
    return 0;
}
