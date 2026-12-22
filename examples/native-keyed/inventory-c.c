#include <stdio.h>
#include <stdlib.h>

#include "inventory.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int entries = 0;

static polyglue_status POLYGLUE_CALL echo(void* cookie, inventory_stock stock, inventory_inventory_echo_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    ++entries;
    return submit(resultCookie, stock);
}

/* The provider returns duplicates for a single input value, which the generated call rejects. */
static polyglue_status POLYGLUE_CALL codes(void* cookie, inventory_set_int64 values, inventory_inventory_codes_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const int64_t repeated[2] = {5, 5};
    const inventory_set_int64 duplicate = {repeated, 2};
    (void)cookie;
    ++entries;
    return submit(resultCookie, values.count == 1 ? duplicate : values);
}

static polyglue_status POLYGLUE_CALL group(void* cookie, inventory_list_string names, inventory_inventory_group_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const inventory_map_8_category_list_string empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(resultCookie, empty);
}

static polyglue_status POLYGLUE_CALL lookup(void* cookie, inventory_set_string names, inventory_inventory_lookup_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const inventory_map_6_string_optional_int32 empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(resultCookie, empty);
}

/* The provider answers with the groups in reverse order. */
static polyglue_status POLYGLUE_CALL split(void* cookie, inventory_list_set_int32 groups, inventory_inventory_split_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    inventory_set_int32 reversed[4];

    if (groups.count > 4) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < groups.count; ++index) {
        reversed[index] = groups.items[groups.count - 1 - index];
    }

    return submit(resultCookie, (inventory_list_set_int32){reversed, groups.count});
}

/* The provider answers with the rows in reverse order. */
static polyglue_status POLYGLUE_CALL tables(void* cookie, inventory_list_map_6_string_int32 rows, inventory_inventory_tables_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    inventory_map_6_string_int32 reversed[4];

    if (rows.count > 4) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < rows.count; ++index) {
        reversed[index] = rows.items[rows.count - 1 - index];
    }

    return submit(resultCookie, (inventory_list_map_6_string_int32){reversed, rows.count});
}

/* The provider answers with the serial numbers in reverse order. */
static polyglue_status POLYGLUE_CALL serials(void* cookie, inventory_list_uuid ids, inventory_inventory_serials_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    polyglue_uuid reversed[4];

    if (ids.count > 4) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < ids.count; ++index) {
        reversed[index] = ids.items[ids.count - 1 - index];
    }

    return submit(resultCookie, (inventory_list_uuid){reversed, ids.count});
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* Duplicate set elements and map keys fail at the boundary in both directions, before or after the provider runs. */
int main(void) {
    static const inventory_inventory_table table = {{POLYGLUE_ABI_VERSION, sizeof(inventory_inventory_table)}, echo, codes, group, lookup, split, tables, serials};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(inventory_inventory_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    const int64_t distinct[3] = {9, -1, 4};
    const inventory_set_int64 values = {distinct, 3};
    inventory_set_int64_owned copied = {NULL, 0};
    CHECK(inventory_inventory_codes(owner, values, &copied, NULL) == POLYGLUE_OK && copied.count == 3 && copied.items[0] == 9);
    inventory_set_int64_owned_clear(&copied);

    const int64_t repeated[3] = {4, 9, 4};
    const inventory_set_int64 duplicate = {repeated, 3};
    CHECK(inventory_inventory_codes(owner, duplicate, &copied, NULL) == POLYGLUE_INVALID_ARGUMENT && entries == 1);
    const int64_t single[1] = {1};
    const inventory_set_int64 one = {single, 1};
    CHECK(inventory_inventory_codes(owner, one, &copied, NULL) == POLYGLUE_INVALID_DESCRIPTOR && copied.count == 0);

    const polyglue_bytes_view names[3] = {{(const uint8_t*)"glue", 4}, {(const uint8_t*)"\xc3\xa9", 2}, {(const uint8_t*)"glue", 4}};
    const inventory_set_string text = {names, 3};
    inventory_map_6_string_optional_int32_owned found = {NULL, 0};
    CHECK(inventory_inventory_lookup(owner, text, &found, NULL) == POLYGLUE_INVALID_ARGUMENT);
    const inventory_set_string accents = {names, 2};
    CHECK(inventory_inventory_lookup(owner, accents, &found, NULL) == POLYGLUE_OK && found.count == 0);

    const inventory_map_6_string_int32_entry counts[2] = {{{(const uint8_t*)"a", 1}, 1}, {{(const uint8_t*)"a", 1}, 2}};
    const inventory_category categories[1] = {INVENTORY_CATEGORY_TOOL};
    inventory_stock stock = {{counts, 2}, {NULL, 0}, {categories, 1}, {NULL, 0}};
    inventory_stock_owned echoed = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}};
    CHECK(inventory_inventory_echo(owner, stock, &echoed, NULL) == POLYGLUE_INVALID_ARGUMENT);

    /* Each set and map in a list is checked on its own, so the same key may appear in two elements but not twice in one. */
    const int32_t low[2] = {1, 2};
    const int32_t high[1] = {2};
    const inventory_set_int32 groups[2] = {{low, 2}, {high, 1}};
    inventory_list_set_int32_owned split = {NULL, 0};
    CHECK(inventory_inventory_split(owner, (inventory_list_set_int32){groups, 2}, &split, NULL) == POLYGLUE_OK && split.count == 2);
    CHECK(split.items[0].count == 1 && split.items[0].items[0] == 2 && split.items[1].count == 2 && split.items[1].items[1] == 2);
    inventory_list_set_int32_owned_clear(&split);
    const int32_t twice[2] = {5, 5};
    const inventory_set_int32 broken[1] = {{twice, 2}};
    CHECK(inventory_inventory_split(owner, (inventory_list_set_int32){broken, 1}, &split, NULL) == POLYGLUE_INVALID_ARGUMENT);

    const inventory_map_6_string_int32_entry first[1] = {{{(const uint8_t*)"a", 1}, 1}};
    const inventory_map_6_string_int32_entry second[2] = {{{(const uint8_t*)"a", 1}, 2}, {{(const uint8_t*)"b", 1}, 3}};
    const inventory_map_6_string_int32 rows[2] = {{first, 1}, {second, 2}};
    inventory_list_map_6_string_int32_owned tabled = {NULL, 0};
    CHECK(inventory_inventory_tables(owner, (inventory_list_map_6_string_int32){rows, 2}, &tabled, NULL) == POLYGLUE_OK && tabled.count == 2);
    CHECK(tabled.items[0].count == 2 && tabled.items[0].items[1].value == 3 && tabled.items[1].count == 1 && tabled.items[1].items[0].value == 1);
    inventory_list_map_6_string_int32_owned_clear(&tabled);

    /* A list of uuid values keeps duplicates and order, unlike a set. */
    polyglue_uuid serial = {{0}};
    polyglue_uuid spare = {{0}};
    serial.bytes[0] = 1;
    spare.bytes[15] = 2;
    const polyglue_uuid listed[3] = {serial, spare, serial};
    inventory_list_uuid_owned ordered = {NULL, 0};
    CHECK(inventory_inventory_serials(owner, (inventory_list_uuid){listed, 3}, &ordered, NULL) == POLYGLUE_OK && ordered.count == 3);
    CHECK(ordered.items[0].bytes[0] == 1 && ordered.items[1].bytes[15] == 2 && ordered.items[2].bytes[0] == 1);
    inventory_list_uuid_owned_clear(&ordered);
    CHECK(inventory_inventory_serials(owner, (inventory_list_uuid){NULL, 0}, &ordered, NULL) == POLYGLUE_OK && ordered.count == 0);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C sets and maps passed");
    return 0;
}
