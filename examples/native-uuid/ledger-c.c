#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_uuid identifier(uint8_t first, uint8_t last) {
    polyglue_uuid value = {{0}};
    value.bytes[0] = first;
    value.bytes[15] = last;
    return value;
}

static int same(polyglue_uuid left, polyglue_uuid right) {
    return memcmp(left.bytes, right.bytes, sizeof(left.bytes)) == 0;
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_uuid id, polyglue_uuid* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = id;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL entry(void* cookie, polyglue_ledger_value_entry value, polyglue_submit_polyglue_ledger_call_ledger_entry submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, value);
}

static polyglue_status POLYGLUE_CALL maybe(void* cookie, polyglue_ledger_optional_uuid id, polyglue_submit_polyglue_ledger_call_ledger_maybe submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, id);
}

/* The provider answers with every entry id, so equal ids from two entries would arrive as a duplicate key. */
static polyglue_status POLYGLUE_CALL keys(void* cookie, polyglue_ledger_list_value_entry entries, polyglue_submit_polyglue_ledger_call_ledger_keys submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    polyglue_uuid ids[8];

    if (entries.count > 8) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < entries.count; ++index) {
        ids[index] = entries.items[index].id;
    }

    const polyglue_ledger_set_uuid set = {ids, entries.count};
    return submit(result, set);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const polyglue_ledger_interface_ledger_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, entry, maybe, keys};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_ledger_interface_ledger_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    const polyglue_uuid first = identifier(0x12, 0xff);
    polyglue_uuid echoed = {{0}};
    CHECK(polyglue_ledger_call_ledger_echo(owner, first, &echoed, NULL) == POLYGLUE_OK && same(echoed, first));

    const polyglue_uuid tags[2] = {identifier(1, 0), identifier(2, 0)};
    const polyglue_ledger_map_4_uuid_int32_entry balances[2] = {{identifier(9, 9), -5}, {identifier(3, 3), 7}};
    const polyglue_ledger_value_entry value = {first, {1, identifier(0xab, 0xcd)}, {tags, 2}, {balances, 2}};
    polyglue_owned_polyglue_ledger_value_entry copy = {0};
    CHECK(polyglue_ledger_call_ledger_entry(owner, value, &copy, NULL) == POLYGLUE_OK);
    CHECK(same(copy.id, first) && copy.parent.present && same(copy.parent.value, identifier(0xab, 0xcd)));
    CHECK(copy.tags.count == 2 && same(copy.tags.items[1], identifier(2, 0)));
    CHECK(copy.balances.count == 2 && copy.balances.items[0].value == -5 && same(copy.balances.items[0].key, identifier(9, 9)));
    polyglue_owned_polyglue_ledger_value_entry_clear(&copy);

    const polyglue_uuid repeated[2] = {identifier(1, 0), identifier(1, 0)};
    const polyglue_ledger_value_entry duplicate = {first, {0, identifier(0, 0)}, {repeated, 2}, {NULL, 0}};
    CHECK(polyglue_ledger_call_ledger_entry(owner, duplicate, &copy, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_owned_polyglue_ledger_optional_uuid absent = {0};
    const polyglue_ledger_optional_uuid none = {0, identifier(0, 0)};
    CHECK(polyglue_ledger_call_ledger_maybe(owner, none, &absent, NULL) == POLYGLUE_OK && !absent.present);

    const polyglue_ledger_value_entry pair[2] = {{first, none, {NULL, 0}, {NULL, 0}}, {identifier(7, 7), none, {NULL, 0}, {NULL, 0}}};
    polyglue_owned_polyglue_ledger_set_uuid ids = {0};
    CHECK(polyglue_ledger_call_ledger_keys(owner, (polyglue_ledger_list_value_entry){pair, 2}, &ids, NULL) == POLYGLUE_OK && ids.count == 2);
    polyglue_owned_polyglue_ledger_set_uuid_clear(&ids);

    const polyglue_ledger_value_entry twins[2] = {{first, none, {NULL, 0}, {NULL, 0}}, {first, none, {NULL, 0}, {NULL, 0}}};
    CHECK(polyglue_ledger_call_ledger_keys(owner, (polyglue_ledger_list_value_entry){twins, 2}, &ids, NULL) == POLYGLUE_INVALID_DESCRIPTOR);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("C uuid passed");
    return 0;
}
