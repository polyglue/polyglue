#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "directory.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static const char ana[] = "Ana";
static const char bob[] = "Bob";

static polyglue_status POLYGLUE_CALL users(void* cookie, int32_t page, directory_directory_users_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const directory_user items[2] = {{1, {(const uint8_t*)ana, 3}}, {2, {(const uint8_t*)bob, 3}}};
    const directory_user_page result = {{items, 2}, page, 2};
    return submit(resultCookie, result);
}

static polyglue_status POLYGLUE_CALL labels(void* cookie, directory_directory_labels_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    (void)submit;
    (void)resultCookie;
    return POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL pair(void* cookie, directory_pair_user_status input, directory_directory_pair_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const directory_pair_status_user swapped = {input.second, input.first};
    return submit(resultCookie, swapped);
}

static polyglue_status POLYGLUE_CALL report(void* cookie, directory_report input, directory_directory_report_submit submit, void* resultCookie, polyglue_error_details** details) {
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
    static const directory_directory_table table = {{POLYGLUE_ABI_VERSION, sizeof(directory_directory_table)}, users, labels, pair, report};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(directory_directory_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    directory_page_user_owned page = {{NULL, 0}, 0, 0};
    CHECK(directory_directory_users(owner, 3, &page, NULL) == POLYGLUE_OK);
    CHECK(page.page == 3 && page.total == 2 && page.items.count == 2 && page.items.items[1].id == 2);
    CHECK(polyglue_value_read(page.items.items[0].name, POLYGLUE_VALUE_UTF8, compare, (void*)ana, NULL) == POLYGLUE_OK);
    directory_page_user_owned_clear(&page);

    const directory_pair_user_status input = {{7, {(const uint8_t*)bob, 3}}, DIRECTORY_STATUS_BLOCKED};
    directory_pair_status_user_owned swapped = {DIRECTORY_STATUS_ACTIVE, {0, POLYGLUE_TOKEN_INIT}};
    CHECK(directory_directory_pair(owner, input, &swapped, NULL) == POLYGLUE_OK);
    CHECK(swapped.first == DIRECTORY_STATUS_BLOCKED && swapped.second.id == 7);
    directory_pair_status_user_owned_clear(&swapped);

    const directory_pair_user_status invalid = {{7, {(const uint8_t*)bob, 3}}, (directory_status)9};
    CHECK(directory_directory_pair(owner, invalid, &swapped, NULL) == POLYGLUE_INVALID_ARGUMENT);

    directory_page_string_owned strings = {POLYGLUE_TOKEN_INIT, 0, 0};
    CHECK(directory_directory_labels(owner, &strings, NULL) == POLYGLUE_PROVIDER_FAILED);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C generics passed");
    return 0;
}
