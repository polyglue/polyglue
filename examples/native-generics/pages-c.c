#include <polyglue/value.h>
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

static const char ana[] = "Ana";
static const char bob[] = "Bob";

static polyglue_status POLYGLUE_CALL users(void* cookie, int32_t page, polyglue_submit_polyglue_directory_call_directory_users submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const polyglue_directory_value_user items[2] = {{1, {(const uint8_t*)ana, 3}}, {2, {(const uint8_t*)bob, 3}}};
    const polyglue_directory_value_user_page result = {{items, 2}, page, 2};
    return submit(resultCookie, result);
}

static polyglue_status POLYGLUE_CALL labels(void* cookie, polyglue_submit_polyglue_directory_call_directory_labels submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    (void)submit;
    (void)resultCookie;
    return POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL pair(void* cookie, polyglue_directory_value_pair_user_enum_status input, polyglue_submit_polyglue_directory_call_directory_pair submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const polyglue_directory_value_pair_enum_status_user swapped = {input.second, input.first};
    return submit(resultCookie, swapped);
}

static polyglue_status POLYGLUE_CALL report(void* cookie, polyglue_directory_value_report input, polyglue_submit_polyglue_directory_call_directory_report submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, input);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
    const char* expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

/* Each concrete instance of a generic record is its own C struct, and a specialization alias is a typedef of it. */
int main(void) {
    static const polyglue_directory_interface_directory_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_directory_interface_directory_table)}, users, labels, pair, report};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_directory_interface_directory_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    polyglue_owned_polyglue_directory_value_page_user page = {{NULL, 0}, 0, 0};
    CHECK(polyglue_directory_call_directory_users(owner, 3, &page, NULL) == POLYGLUE_OK);
    CHECK(page.page == 3 && page.total == 2 && page.items.count == 2 && page.items.items[1].id == 2);
    CHECK(polyglue_value_read(page.items.items[0].name, POLYGLUE_VALUE_UTF8, compare, (void*)ana) == POLYGLUE_OK);
    polyglue_owned_polyglue_directory_value_page_user_clear(&page);

    const polyglue_directory_value_pair_user_enum_status input = {{7, {(const uint8_t*)bob, 3}}, POLYGLUE_DIRECTORY_ENUM_STATUS_BLOCKED};
    polyglue_owned_polyglue_directory_value_pair_enum_status_user swapped = {POLYGLUE_DIRECTORY_ENUM_STATUS_ACTIVE, {0, {{0, 0}, 0, 0}}};
    CHECK(polyglue_directory_call_directory_pair(owner, input, &swapped, NULL) == POLYGLUE_OK);
    CHECK(swapped.first == POLYGLUE_DIRECTORY_ENUM_STATUS_BLOCKED && swapped.second.id == 7);
    polyglue_owned_polyglue_directory_value_pair_enum_status_user_clear(&swapped);

    const polyglue_directory_value_pair_user_enum_status invalid = {{7, {(const uint8_t*)bob, 3}}, (polyglue_directory_enum_status)9};
    CHECK(polyglue_directory_call_directory_pair(owner, invalid, &swapped, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_owned_polyglue_directory_value_page_string strings = {{{0, 0}, 0, 0}, 0, 0};
    CHECK(polyglue_directory_call_directory_labels(owner, &strings, NULL) == POLYGLUE_PROVIDER_FAILED);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C generics passed");
    return 0;
}
