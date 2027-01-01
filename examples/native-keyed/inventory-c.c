#include <inventory/inventory.h>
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

static int entries = 0;

static polyglue_status echo(void* cookie, inventory_stock stock, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++entries;
    return polyglue_submit(reply, &stock, sizeof(stock), details);
}

/* The provider returns duplicates for a single input value, which the generated call rejects. */
static polyglue_status codes(void* cookie, polyglue_list values, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++entries;
    static const int64_t repeated[] = {5, 5};
    const polyglue_list result = values.count == 1 ? (polyglue_list){repeated, 2} : values;
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* The provider puts every name in the food category. */
static polyglue_status group(void* cookie, polyglue_list names, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    static const inventory_category food = INVENTORY_CATEGORY_FOOD;
    const polyglue_map result = {&food, &names, 1};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* The provider knows the stock of the first name only. */
static polyglue_status lookup(void* cookie, polyglue_list names, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    static const int32_t stock = 3;
    const int32_t* found[4] = {&stock};

    if (names.count > 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("Too many names"), details);
    }

    const polyglue_map result = {names.items, found, names.count};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* The provider answers with the groups in reverse order. */
static polyglue_status split(void* cookie, polyglue_list groups, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_list* items = groups.items;
    polyglue_list reversed[4];

    if (groups.count > 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("Too many groups"), details);
    }

    for (uint64_t index = 0; index < groups.count; ++index) {
        reversed[index] = items[groups.count - 1 - index];
    }

    const polyglue_list result = {reversed, groups.count};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* The provider answers with the rows in reverse order. */
static polyglue_status tables(void* cookie, polyglue_list rows, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_map* items = rows.items;
    polyglue_map reversed[4];

    if (rows.count > 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("Too many rows"), details);
    }

    for (uint64_t index = 0; index < rows.count; ++index) {
        reversed[index] = items[rows.count - 1 - index];
    }

    const polyglue_list result = {reversed, rows.count};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* The provider answers with the serial numbers in reverse order. */
static polyglue_status serials(void* cookie, polyglue_list ids, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_uuid* items = ids.items;
    polyglue_uuid reversed[4];

    if (ids.count > 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("Too many serial numbers"), details);
    }

    for (uint64_t index = 0; index < ids.count; ++index) {
        reversed[index] = items[ids.count - 1 - index];
    }

    const polyglue_list result = {reversed, ids.count};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

static void check_codes(polyglue_token inventory) {
    const int64_t distinct[] = {9, -1, 4};
    polyglue_list copied;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(inventory_codes(inventory, (polyglue_list){distinct, 3}, &copied, &owner, NULL) == POLYGLUE_OK && copied.count == 3);
    int64_t sum = 0;

    for (uint64_t index = 0; index < copied.count; ++index) {
        sum += ((const int64_t*)copied.items)[index];
    }

    CHECK(sum == 12);
    polyglue_value_clear(&owner);

    const int64_t repeated[] = {4, 9, 4};
    CHECK(inventory_codes(inventory, (polyglue_list){repeated, 3}, &copied, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && entries == 1);
    CHECK(inventory_codes(inventory, (polyglue_list){repeated, 1}, &copied, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR && entries == 2);
    CHECK(polyglue_value_is_empty(owner));
}

static void check_names(polyglue_token inventory) {
    const polyglue_bytes_view names[] = {polyglue_text("glue"), polyglue_text("\xc3\xa9"), polyglue_text("glue")};
    polyglue_map found;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(inventory_lookup(inventory, (polyglue_list){names, 3}, &found, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(inventory_lookup(inventory, (polyglue_list){names, 2}, &found, &owner, NULL) == POLYGLUE_OK && found.count == 2);
    const polyglue_bytes_view* keys = found.keys;
    const int32_t* const* values = found.values;
    const int glue = same_text(keys[0], "glue") ? 0 : 1;
    CHECK(same_text(keys[glue], "glue") && same_text(keys[1 - glue], "\xc3\xa9"));
    CHECK((values[0] == NULL) != (values[1] == NULL) && *(values[0] ? values[0] : values[1]) == 3);
    polyglue_value_clear(&owner);

    polyglue_map groups;
    CHECK(inventory_group(inventory, (polyglue_list){names, 3}, &groups, &owner, NULL) == POLYGLUE_OK && groups.count == 1);
    const polyglue_list* food = groups.values;
    CHECK(*(const inventory_category*)groups.keys == INVENTORY_CATEGORY_FOOD && food->count == 3 && same_text(((const polyglue_bytes_view*)food->items)[2], "glue"));
    polyglue_value_clear(&owner);
}

static void check_stock(polyglue_token inventory) {
    const polyglue_bytes_view keys[] = {polyglue_text("a"), polyglue_text("a"), polyglue_text("b")};
    const int32_t counts[] = {1, 2, 3};
    const uint64_t itemKey = UINT64_MAX;
    const inventory_item item = {polyglue_text("saw"), {&keys[1], 2}};
    const inventory_category category = INVENTORY_CATEGORY_TOOL;
    const uint8_t switches[] = {0, 1};
    inventory_stock stock = {{keys, counts, 2}, {&itemKey, &item, 1}, {&category, 1}, {switches, 2}};
    inventory_stock echoed;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const int before = entries;
    CHECK(inventory_echo(inventory, stock, &echoed, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && entries == before);

    stock.counts = (polyglue_map){&keys[1], &counts[1], 2};
    CHECK(inventory_echo(inventory, stock, &echoed, &owner, NULL) == POLYGLUE_OK && entries == before + 1);
    CHECK(echoed.counts.count == 2 && echoed.items.count == 1 && echoed.categories.count == 1 && echoed.switches.count == 2);
    const inventory_item* echoedItem = echoed.items.values;
    CHECK(*(const uint64_t*)echoed.items.keys == UINT64_MAX && same_text(echoedItem->name, "saw") && echoedItem->tags.count == 2);
    CHECK(*(const inventory_category*)echoed.categories.items == INVENTORY_CATEGORY_TOOL);
    polyglue_value_clear(&owner);
}

/* Each set and map in a list is checked on its own, so the same key may appear in two elements but not twice in one. */
static void check_nested(polyglue_token inventory) {
    const int32_t numbers[] = {1, 2, 2};
    const polyglue_list groups[] = {{numbers, 2}, {&numbers[2], 1}};
    polyglue_list result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(inventory_split(inventory, (polyglue_list){groups, 2}, &result, &owner, NULL) == POLYGLUE_OK && result.count == 2);
    const polyglue_list* sets = result.items;
    CHECK(sets[0].count == 1 && *(const int32_t*)sets[0].items == 2 && sets[1].count == 2);
    polyglue_value_clear(&owner);

    const polyglue_list broken = {&numbers[1], 2};
    CHECK(inventory_split(inventory, (polyglue_list){&broken, 1}, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);

    const polyglue_bytes_view keys[] = {polyglue_text("a"), polyglue_text("b")};
    const int32_t first[] = {1};
    const int32_t second[] = {2, 3};
    const polyglue_map rows[] = {{keys, first, 1}, {keys, second, 2}};
    CHECK(inventory_tables(inventory, (polyglue_list){rows, 2}, &result, &owner, NULL) == POLYGLUE_OK && result.count == 2);
    const polyglue_map* tabled = result.items;
    const int b = same_text(((const polyglue_bytes_view*)tabled[0].keys)[1], "b");
    CHECK(tabled[0].count == 2 && ((const int32_t*)tabled[0].values)[b] == 3);
    CHECK(tabled[1].count == 1 && *(const int32_t*)tabled[1].values == 1);
    polyglue_value_clear(&owner);
}

/* A list of uuid values keeps duplicates and order, unlike a set. */
static void check_serials(polyglue_token inventory) {
    const polyglue_uuid serial = {{1}};
    const polyglue_uuid spare = {{[15] = 2}};
    const polyglue_uuid listed[] = {serial, spare, spare};
    polyglue_list result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(inventory_serials(inventory, (polyglue_list){listed, 3}, &result, &owner, NULL) == POLYGLUE_OK && result.count == 3);
    const polyglue_uuid* ordered = result.items;
    CHECK(ordered[0].bytes[15] == 2 && ordered[1].bytes[15] == 2 && ordered[2].bytes[0] == 1);
    polyglue_value_clear(&owner);
    CHECK(inventory_serials(inventory, (polyglue_list){NULL, 0}, &result, &owner, NULL) == POLYGLUE_OK && result.count == 0);
    polyglue_value_clear(&owner);
}

/* Duplicate set elements and map keys fail at the boundary in both directions, before or after the provider runs. */
int main(void) {
    static const inventory_table table = {echo, codes, group, lookup, split, tables, serials};
    polyglue_token inventory = POLYGLUE_TOKEN_INIT;
    CHECK(inventory_implement(&table, NULL, NULL, NULL, &inventory, NULL) == POLYGLUE_OK);

    check_codes(inventory);
    check_names(inventory);
    check_stock(inventory);
    check_nested(inventory);
    check_serials(inventory);

    CHECK(polyglue_provider_release(inventory, NULL) == POLYGLUE_OK);
    puts("C sets and maps passed");
    return 0;
}
