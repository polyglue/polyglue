#include <names/bridge.h>
#include <names/constants.h>
#include <names/conversion.h>
#include <names/store.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status fetch(void* cookie, uint64_t id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const names_account account = {id, polyglue_text("Ana")};
    return polyglue_submit(reply, &account, sizeof(account), details);
}

static polyglue_status availability(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const names_availability current = NAMES_AVAILABILITY_ON;
    return polyglue_submit(reply, &current, sizeof(current), details);
}

static polyglue_status entry(void* cookie, uint64_t id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const names_account account = {id, polyglue_text("Bo")};
    const names_entry result = {NAMES_ENTRY_ACCOUNT, &account};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status echo(void* cookie, names_entry value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status convert(void* cookie, names_account user, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const names_account accounts[] = {user, user};
    const polyglue_list history = {accounts, 2};
    const names_entry result = {NAMES_ENTRY_HISTORY, &history};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status cross(void* cookie, polyglue_token conversion, names_account user, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    names_entry entries[2] = {{0, NULL}, {NAMES_ENTRY_ACCOUNT, &user}};
    const polyglue_list result = {entries, 2};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(names_conversion_convert(conversion, user, &entries[0], &owner, NULL) == POLYGLUE_OK);
    const polyglue_status status = polyglue_submit(reply, &result, sizeof(result), details);
    polyglue_value_clear(&owner);
    return status;
}

/* Every case of the entry has the name of a type of the module. */
static void check_entries(polyglue_token store) {
    names_entry result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(names_store_entry(store, 6, &result, &owner, NULL) == POLYGLUE_OK && result.tag == NAMES_ENTRY_ACCOUNT);
    CHECK(((const names_account*)result.value)->accountId == 6);
    polyglue_value_clear(&owner);

    const names_availability paused = NAMES_AVAILABILITY_PAUSED;
    CHECK(names_store_echo(store, (names_entry){NAMES_ENTRY_AVAILABILITY, &paused}, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(result.tag == NAMES_ENTRY_AVAILABILITY && *(const names_availability*)result.value == NAMES_AVAILABILITY_PAUSED);
    polyglue_value_clear(&owner);

    names_availability current = NAMES_AVAILABILITY_PAUSED;
    CHECK(names_store_echo(store, (names_entry){NAMES_ENTRY_ACCOUNT_STORE, &store}, &result, &owner, NULL) == POLYGLUE_OK && result.tag == NAMES_ENTRY_ACCOUNT_STORE);
    CHECK(names_store_availability(*(const polyglue_token*)result.value, &current, NULL) == POLYGLUE_OK && current == NAMES_AVAILABILITY_ON);
    polyglue_value_clear(&owner);
}

/* The interfaces named Conversion and Bridge share their names with generated helpers. */
static void check_bridge(void) {
    static const names_conversion_table conversionTable = {convert};
    static const names_bridge_table bridgeTable = {cross};
    polyglue_token conversion = POLYGLUE_TOKEN_INIT;
    polyglue_token bridge = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_list crossed;
    CHECK(names_conversion_implement(&conversionTable, NULL, NULL, NULL, &conversion, NULL) == POLYGLUE_OK);
    CHECK(names_bridge_implement(&bridgeTable, NULL, NULL, NULL, &bridge, NULL) == POLYGLUE_OK);

    const names_account user = {5, polyglue_text("Ana")};
    CHECK(names_bridge_cross(bridge, conversion, user, &crossed, &owner, NULL) == POLYGLUE_OK && crossed.count == 2);
    const names_entry* entries = crossed.items;
    CHECK(entries[0].tag == NAMES_ENTRY_HISTORY && ((const polyglue_list*)entries[0].value)->count == 2 && entries[1].tag == NAMES_ENTRY_ACCOUNT);
    polyglue_value_clear(&owner);
    CHECK(polyglue_provider_release(bridge, NULL) == POLYGLUE_OK && polyglue_provider_release(conversion, NULL) == POLYGLUE_OK);
}

/* An explicit C name replaces the derived stem of a type, field, enum value, operation or constant. */
int main(void) {
    static const names_store_table table = {fetch, availability, entry, echo};
    polyglue_token store = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    names_account account;
    names_availability current = NAMES_AVAILABILITY_PAUSED;
    CHECK(names_store_implement(&table, NULL, NULL, NULL, &store, NULL) == POLYGLUE_OK);
    CHECK(names_store_fetch(store, 9, &account, &owner, NULL) == POLYGLUE_OK && account.accountId == 9);
    polyglue_value_clear(&owner);
    CHECK(names_store_availability(store, &current, NULL) == POLYGLUE_OK && current == NAMES_AVAILABILITY_ON && NAMES_LIMIT == 4);

    check_entries(store);
    check_bridge();
    CHECK(polyglue_provider_release(store, NULL) == POLYGLUE_OK);
    puts("C names passed");
    return 0;
}
