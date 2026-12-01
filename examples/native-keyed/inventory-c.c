#include <stdio.h>
#include <stdlib.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int entries = 0;

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_inventory_value_stock stock, polyglue_submit_polyglue_inventory_call_inventory_echo submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    ++entries;
    return submit(resultCookie, stock);
}

/* The provider returns duplicates for a single input value, which the generated call rejects. */
static polyglue_status POLYGLUE_CALL codes(void* cookie, polyglue_inventory_set_int64 values, polyglue_submit_polyglue_inventory_call_inventory_codes submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const int64_t repeated[2] = {5, 5};
    const polyglue_inventory_set_int64 duplicate = {repeated, 2};
    (void)cookie;
    ++entries;
    return submit(resultCookie, values.count == 1 ? duplicate : values);
}

static polyglue_status POLYGLUE_CALL group(void* cookie, polyglue_inventory_list_string names, polyglue_submit_polyglue_inventory_call_inventory_group submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_inventory_map_13_enum_category_list_string empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(resultCookie, empty);
}

static polyglue_status POLYGLUE_CALL lookup(void* cookie, polyglue_inventory_set_string names, polyglue_submit_polyglue_inventory_call_inventory_lookup submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_inventory_map_6_string_optional_int32 empty = {NULL, 0};
    (void)cookie;
    (void)names;
    ++entries;
    return submit(resultCookie, empty);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* Duplicate set elements and map keys fail at the boundary in both directions, before or after the provider runs. */
int main(void) {
    static const polyglue_inventory_interface_inventory_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_inventory_interface_inventory_table)}, echo, codes, group, lookup};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_inventory_interface_inventory_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    const int64_t distinct[3] = {9, -1, 4};
    const polyglue_inventory_set_int64 values = {distinct, 3};
    polyglue_owned_polyglue_inventory_set_int64 copied = {NULL, 0};
    CHECK(polyglue_inventory_call_inventory_codes(owner, values, &copied, NULL) == POLYGLUE_OK && copied.count == 3 && copied.items[0] == 9);
    polyglue_owned_polyglue_inventory_set_int64_clear(&copied);

    const int64_t repeated[3] = {4, 9, 4};
    const polyglue_inventory_set_int64 duplicate = {repeated, 3};
    CHECK(polyglue_inventory_call_inventory_codes(owner, duplicate, &copied, NULL) == POLYGLUE_INVALID_ARGUMENT && entries == 1);
    const int64_t single[1] = {1};
    const polyglue_inventory_set_int64 one = {single, 1};
    CHECK(polyglue_inventory_call_inventory_codes(owner, one, &copied, NULL) == POLYGLUE_INVALID_DESCRIPTOR && copied.count == 0);

    const polyglue_bytes_view names[3] = {{(const uint8_t*)"glue", 4}, {(const uint8_t*)"\xc3\xa9", 2}, {(const uint8_t*)"glue", 4}};
    const polyglue_inventory_set_string text = {names, 3};
    polyglue_owned_polyglue_inventory_map_6_string_optional_int32 found = {NULL, 0};
    CHECK(polyglue_inventory_call_inventory_lookup(owner, text, &found, NULL) == POLYGLUE_INVALID_ARGUMENT);
    const polyglue_inventory_set_string accents = {names, 2};
    CHECK(polyglue_inventory_call_inventory_lookup(owner, accents, &found, NULL) == POLYGLUE_OK && found.count == 0);

    const polyglue_inventory_map_6_string_int32_entry counts[2] = {{{(const uint8_t*)"a", 1}, 1}, {{(const uint8_t*)"a", 1}, 2}};
    const polyglue_inventory_enum_category categories[1] = {POLYGLUE_INVENTORY_ENUM_CATEGORY_TOOL};
    polyglue_inventory_value_stock stock = {{counts, 2}, {NULL, 0}, {categories, 1}, {NULL, 0}};
    polyglue_owned_polyglue_inventory_value_stock echoed = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}};
    CHECK(polyglue_inventory_call_inventory_echo(owner, stock, &echoed, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C sets and maps passed");
    return 0;
}
