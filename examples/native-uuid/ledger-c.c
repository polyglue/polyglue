#include <ledger/entry.h>
#include <ledger/ledger.h>
#include <polyglue/uuid.h>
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

static polyglue_uuid identifier(uint8_t first, uint8_t last) {
    polyglue_uuid value = {{0}};
    value.bytes[0] = first;
    value.bytes[15] = last;
    return value;
}

static int same(polyglue_uuid left, polyglue_uuid right) {
    return memcmp(left.bytes, right.bytes, sizeof(left.bytes)) == 0;
}

static polyglue_status echo(void* cookie, polyglue_uuid id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &id, sizeof(id), details);
}

static polyglue_status entry(void* cookie, ledger_entry entry, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &entry, sizeof(entry), details);
}

static polyglue_status maybe(void* cookie, const polyglue_uuid* id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &id, sizeof(id), details);
}

/* The ledger answers with every entry id, so equal ids from two entries arrive as a duplicate key. */
static polyglue_status keys(void* cookie, polyglue_list entries, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const ledger_entry* items = entries.items;
    polyglue_uuid ids[8];

    if (entries.count > 8) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The ledger lists eight entries"), details);
    }

    for (uint64_t index = 0; index < entries.count; ++index) {
        ids[index] = items[index].id;
    }

    const polyglue_list set = {ids, entries.count};
    return polyglue_submit(reply, &set, sizeof(set), details);
}

int main(void) {
    static const ledger_ledger_table table = {echo, entry, maybe, keys};
    polyglue_token ledger = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(ledger_ledger_implement(&table, NULL, NULL, NULL, &ledger, NULL) == POLYGLUE_OK);

    const polyglue_uuid first = identifier(0x12, 0xff);
    polyglue_uuid echoed = {{0}};
    CHECK(ledger_ledger_echo(ledger, first, &echoed, NULL) == POLYGLUE_OK && same(echoed, first));

    /* Sets and maps come back in the order of their keys. */
    const polyglue_uuid parent = identifier(0xab, 0xcd);
    const polyglue_uuid tags[] = {identifier(1, 0), identifier(2, 0)};
    const polyglue_uuid accounts[] = {identifier(9, 9), identifier(3, 3)};
    const int32_t balances[] = {-5, 7};
    const ledger_entry value = {first, &parent, {tags, 2}, {accounts, balances, 2}};
    ledger_entry copy;
    CHECK(ledger_ledger_entry(ledger, value, &copy, &owner, NULL) == POLYGLUE_OK);
    CHECK(same(copy.id, first) && copy.parent != NULL && same(*copy.parent, parent));
    const polyglue_uuid* copiedTags = copy.tags.items;
    CHECK(copy.tags.count == 2 && same(copiedTags[0], tags[0]) && same(copiedTags[1], tags[1]));
    const polyglue_uuid* copiedAccounts = copy.balances.keys;
    const int32_t* copiedBalances = copy.balances.values;
    CHECK(copy.balances.count == 2 && same(copiedAccounts[0], accounts[1]) && copiedBalances[0] == 7 && same(copiedAccounts[1], accounts[0]) && copiedBalances[1] == -5);
    polyglue_value_clear(&owner);

    const polyglue_uuid repeated[] = {tags[0], tags[0]};
    const ledger_entry duplicate = {first, NULL, {repeated, 2}, {NULL, NULL, 0}};
    CHECK(ledger_ledger_entry(ledger, duplicate, &copy, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);

    const polyglue_uuid* found = &first;
    CHECK(ledger_ledger_maybe(ledger, NULL, &found, &owner, NULL) == POLYGLUE_OK && found == NULL);
    polyglue_value_clear(&owner);
    CHECK(ledger_ledger_maybe(ledger, &first, &found, &owner, NULL) == POLYGLUE_OK && found != NULL && same(*found, first));
    polyglue_value_clear(&owner);

    ledger_entry pair[] = {{first, NULL, {NULL, 0}, {NULL, NULL, 0}}, {identifier(7, 7), NULL, {NULL, 0}, {NULL, NULL, 0}}};
    polyglue_list ids;
    CHECK(ledger_ledger_keys(ledger, (polyglue_list){pair, 2}, &ids, &owner, NULL) == POLYGLUE_OK && ids.count == 2);
    polyglue_value_clear(&owner);

    pair[1].id = first;
    CHECK(ledger_ledger_keys(ledger, (polyglue_list){pair, 2}, &ids, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_provider_release(ledger, NULL) == POLYGLUE_OK);
    puts("C uuid passed");
    return 0;
}
