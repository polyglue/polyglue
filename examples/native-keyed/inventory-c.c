#include "polyglue-native.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int entries = 0;

static pg_status PG_CALL echo(void *cookie, pg_inventory_value_stock stock, polyglue_submit_pg_inventory_call_inventory_echo submit, void *result_cookie) {
    (void)cookie;
    ++entries;
    return submit(result_cookie, stock);
}

/* The provider returns duplicates for a single input value, which the generated call rejects. */
static pg_status PG_CALL codes(void *cookie, pg_inventory_set_int64 values, polyglue_submit_pg_inventory_call_inventory_codes submit, void *result_cookie) {
    const int64_t repeated[2] = {5, 5};
    const pg_inventory_set_int64 duplicate = {repeated, 2};
    (void)cookie;
    ++entries;
    return submit(result_cookie, values.count == 1 ? duplicate : values);
}

static pg_status PG_CALL group(void *cookie, pg_inventory_list_string names, polyglue_submit_pg_inventory_call_inventory_group submit, void *result_cookie) {
    const pg_inventory_map_13_enum_category_list_string empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(result_cookie, empty);
}

static pg_status PG_CALL lookup(void *cookie, pg_inventory_set_string names, polyglue_submit_pg_inventory_call_inventory_lookup submit, void *result_cookie) {
    const pg_inventory_map_6_string_optional_int32 empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(result_cookie, empty);
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

/* Duplicate set elements and map keys fail at the boundary in both directions, before or after the provider runs. */
int main(void) {
    static const pg_inventory_interface_inventory_table table = {{PG_ABI_VERSION, sizeof(pg_inventory_interface_inventory_table)}, echo, codes, group, lookup};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_inventory_interface_inventory_bind(context, &table, NULL, destroy, &owner) == PG_OK);

    const int64_t distinct[3] = {9, -1, 4};
    const pg_inventory_set_int64 values = {distinct, 3};
    polyglue_owned_pg_inventory_set_int64 copied = {NULL, 0};
    CHECK(pg_inventory_call_inventory_codes(owner, values, &copied) == PG_OK && copied.count == 3 && copied.items[0] == 9);
    polyglue_owned_pg_inventory_set_int64_clear(&copied);

    const int64_t repeated[3] = {4, 9, 4};
    const pg_inventory_set_int64 duplicate = {repeated, 3};
    CHECK(pg_inventory_call_inventory_codes(owner, duplicate, &copied) == PG_INVALID_ARGUMENT && entries == 1);
    const int64_t single[1] = {1};
    const pg_inventory_set_int64 one = {single, 1};
    CHECK(pg_inventory_call_inventory_codes(owner, one, &copied) == PG_INVALID_DESCRIPTOR && copied.count == 0);

    const pg_bytes_view names[3] = {{(const uint8_t *)"glue", 4}, {(const uint8_t *)"\xc3\xa9", 2}, {(const uint8_t *)"glue", 4}};
    const pg_inventory_set_string text = {names, 3};
    polyglue_owned_pg_inventory_map_6_string_optional_int32 found = {NULL, 0};
    CHECK(pg_inventory_call_inventory_lookup(owner, text, &found) == PG_INVALID_ARGUMENT);
    const pg_inventory_set_string accents = {names, 2};
    CHECK(pg_inventory_call_inventory_lookup(owner, accents, &found) == PG_OK && found.count == 0);

    const pg_inventory_map_6_string_int32_entry counts[2] = {{{(const uint8_t *)"a", 1}, 1}, {{(const uint8_t *)"a", 1}, 2}};
    const pg_inventory_enum_category categories[1] = {PG_INVENTORY_ENUM_CATEGORY_TOOL};
    pg_inventory_value_stock stock = {{counts, 2}, {NULL, 0}, {categories, 1}, {NULL, 0}};
    polyglue_owned_pg_inventory_value_stock echoed = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}};
    CHECK(pg_inventory_call_inventory_echo(owner, stock, &echoed) == PG_INVALID_ARGUMENT);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C sets and maps passed");
    return 0;
}
