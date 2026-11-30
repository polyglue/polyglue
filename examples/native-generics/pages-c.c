#include "polyglue-native.h"

#include <polyglue/value.h>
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

static const char ana[] = "Ana";
static const char bob[] = "Bob";

static pg_status PG_CALL users(void *cookie, int32_t page, polyglue_submit_pg_directory_call_directory_users submit, void *result_cookie) {
    (void)cookie;
    const pg_directory_value_user items[2] = {{1, {(const uint8_t *)ana, 3}}, {2, {(const uint8_t *)bob, 3}}};
    const pg_directory_value_user_page result = {{items, 2}, page, 2};
    return submit(result_cookie, result);
}

static pg_status PG_CALL labels(void *cookie, polyglue_submit_pg_directory_call_directory_labels submit, void *result_cookie) {
    (void)cookie;
    (void)submit;
    (void)result_cookie;
    return PG_PROVIDER_FAILED;
}

static pg_status PG_CALL pair(void *cookie, pg_directory_value_pair_user_enum_status input, polyglue_submit_pg_directory_call_directory_pair submit, void *result_cookie) {
    (void)cookie;
    const pg_directory_value_pair_enum_status_user swapped = {input.second, input.first};
    return submit(result_cookie, swapped);
}

static pg_status PG_CALL report(void *cookie, pg_directory_value_report input, polyglue_submit_pg_directory_call_directory_report submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, input);
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

static pg_status PG_CALL compare(void *cookie, pg_bytes_view view) {
    const char *expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? PG_OK : PG_PROVIDER_FAILED;
}

/* Each concrete instance of a generic record is its own C struct, and a specialization alias is a typedef of it. */
int main(void) {
    static const pg_directory_interface_directory_table table = {{PG_ABI_VERSION, sizeof(pg_directory_interface_directory_table)}, users, labels, pair, report};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_directory_interface_directory_bind(context, &table, NULL, destroy, &owner) == PG_OK);

    polyglue_owned_pg_directory_value_page_user page = {{NULL, 0}, 0, 0};
    CHECK(pg_directory_call_directory_users(owner, 3, &page) == PG_OK);
    CHECK(page.page == 3 && page.total == 2 && page.items.count == 2 && page.items.items[1].id == 2);
    CHECK(pg_value_read(page.items.items[0].name, PG_VALUE_UTF8, compare, (void *)ana) == PG_OK);
    polyglue_owned_pg_directory_value_page_user_clear(&page);

    const pg_directory_value_pair_user_enum_status input = {{7, {(const uint8_t *)bob, 3}}, PG_DIRECTORY_ENUM_STATUS_BLOCKED};
    polyglue_owned_pg_directory_value_pair_enum_status_user swapped = {PG_DIRECTORY_ENUM_STATUS_ACTIVE, {0, {{0, 0}, 0, 0}}};
    CHECK(pg_directory_call_directory_pair(owner, input, &swapped) == PG_OK);
    CHECK(swapped.first == PG_DIRECTORY_ENUM_STATUS_BLOCKED && swapped.second.id == 7);
    polyglue_owned_pg_directory_value_pair_enum_status_user_clear(&swapped);

    const pg_directory_value_pair_user_enum_status invalid = {{7, {(const uint8_t *)bob, 3}}, (pg_directory_enum_status)9};
    CHECK(pg_directory_call_directory_pair(owner, invalid, &swapped) == PG_INVALID_ARGUMENT);

    polyglue_owned_pg_directory_value_page_string strings = {{{0, 0}, 0, 0}, 0, 0};
    CHECK(pg_directory_call_directory_labels(owner, &strings) == PG_PROVIDER_FAILED);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C generics passed");
    return 0;
}
