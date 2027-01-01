#include <directory/directory.h>
#include <directory/user-page.h>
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

static polyglue_status users(void* cookie, int32_t page, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const directory_user items[] = {{1, polyglue_text("Ana")}, {2, polyglue_text("Bob")}};
    const directory_user_page result = {{items, 2}, page, 2};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status labels(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)reply;
    return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("The directory has no labels"), details);
}

static polyglue_status pair(void* cookie, directory_pair_user_status input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const directory_pair_status_user swapped = {input.second, input.first};
    return polyglue_submit(reply, &swapped, sizeof(swapped), details);
}

static polyglue_status report(void* cookie, directory_report input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

static void check_report(polyglue_token directory) {
    const directory_status statuses[] = {DIRECTORY_STATUS_ACTIVE, DIRECTORY_STATUS_BLOCKED};
    const directory_user zoe = {3, polyglue_text("Zoe")};
    const directory_page_user latest = {{&zoe, 1}, 5, 1};
    const int32_t numbers[] = {1, 2};
    const directory_page_int32 pages[] = {{{numbers, 2}, 1, 2}, {{NULL, 0}, 9, 0}};
    const directory_report input = {{{statuses, 2}, 1, 2}, &latest, {{pages, 2}, 1, 2}};
    directory_report copy;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(directory_directory_report(directory, input, &copy, &owner, NULL) == POLYGLUE_OK);

    const directory_status* copiedStatuses = copy.statuses.items.items;
    CHECK(copy.statuses.items.count == 2 && copiedStatuses[1] == DIRECTORY_STATUS_BLOCKED);

    CHECK(copy.latest != NULL && copy.latest->page == 5 && copy.latest->items.count == 1);
    const directory_user* copiedUser = copy.latest->items.items;
    CHECK(copiedUser->id == 3 && same_text(copiedUser->name, "Zoe"));

    CHECK(copy.nested.items.count == 2);
    const directory_page_int32* copiedPages = copy.nested.items.items;
    CHECK(copiedPages[0].items.count == 2 && memcmp(copiedPages[0].items.items, numbers, sizeof(numbers)) == 0);
    CHECK(copiedPages[1].items.count == 0 && copiedPages[1].page == 9);
    polyglue_value_clear(&owner);
}

/* Each concrete instance of a generic record is its own C struct, and a specialization alias is a typedef of it. */
int main(void) {
    static const directory_directory_table table = {users, labels, pair, report};
    polyglue_token directory = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(directory_directory_implement(&table, NULL, NULL, NULL, &directory, NULL) == POLYGLUE_OK);

    directory_user_page page;
    CHECK(directory_directory_users(directory, 3, &page, &owner, NULL) == POLYGLUE_OK);
    CHECK(page.page == 3 && page.total == 2 && page.items.count == 2);
    const directory_user* listed = page.items.items;
    CHECK(same_text(listed[0].name, "Ana") && listed[1].id == 2);
    polyglue_value_clear(&owner);

    directory_pair_user_status input = {{7, polyglue_text("Bob")}, DIRECTORY_STATUS_BLOCKED};
    directory_pair_status_user swapped;
    CHECK(directory_directory_pair(directory, input, &swapped, &owner, NULL) == POLYGLUE_OK);
    CHECK(swapped.first == DIRECTORY_STATUS_BLOCKED && swapped.second.id == 7);
    polyglue_value_clear(&owner);

    input.second = (directory_status)9;
    CHECK(directory_directory_pair(directory, input, &swapped, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_value_is_empty(owner));

    directory_page_string strings;
    CHECK(directory_directory_labels(directory, &strings, &owner, NULL) == POLYGLUE_PROVIDER_FAILED && polyglue_value_is_empty(owner));

    check_report(directory);
    CHECK(polyglue_provider_release(directory, NULL) == POLYGLUE_OK);
    puts("C generics passed");
    return 0;
}
