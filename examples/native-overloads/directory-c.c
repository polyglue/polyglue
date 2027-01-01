#include <overloads/directory.h>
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

static polyglue_status submit_user(uint64_t id, polyglue_reply* reply, polyglue_error_details** details) {
    const overloads_user user = {id, polyglue_text("Ana")};
    return polyglue_submit(reply, &user, sizeof(user), details);
}

static polyglue_status find_id(void* cookie, uint64_t id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_user(id, reply, details);
}

static polyglue_status find_name(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_user(name.size, reply, details);
}

static polyglue_status find_first(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_user(1, reply, details);
}

static polyglue_status count_active(void* cookie, uint8_t active, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t count = active ? 10 : 0;
    return polyglue_submit(reply, &count, sizeof(count), details);
}

static polyglue_status count_limited(void* cookie, uint8_t active, int32_t limit, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t count = active ? limit : 0;
    return polyglue_submit(reply, &count, sizeof(count), details);
}

static polyglue_status submit_tag(const char* tag, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_bytes_view view = polyglue_text(tag);
    return polyglue_submit(reply, &view, sizeof(view), details);
}

static polyglue_status tag_small(void* cookie, int32_t value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)value;
    return submit_tag("small", reply, details);
}

static polyglue_status tag_large(void* cookie, int64_t value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)value;
    return submit_tag("large", reply, details);
}

static void check_tag(polyglue_bytes_view tag, polyglue_token* owner, const char* expected) {
    CHECK(tag.size == strlen(expected) && memcmp(tag.data, expected, (size_t)tag.size) == 0);
    polyglue_value_clear(owner);
}

/* Each overload has its own C symbol derived from its argument types, unless an explicit C name chooses one. */
int main(void) {
    static const overloads_directory_table table = {find_id, find_name, find_first, count_active, count_limited, tag_small, tag_large};
    polyglue_token directory = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    overloads_user user;
    polyglue_bytes_view tag;
    int32_t count = 0;
    CHECK(overloads_directory_implement(&table, NULL, NULL, NULL, &directory, NULL) == POLYGLUE_OK);

    CHECK(overloads_directory_find_uint64(directory, 7, &user, &owner, NULL) == POLYGLUE_OK && user.id == 7);
    polyglue_value_clear(&owner);
    CHECK(overloads_directory_find_string(directory, polyglue_text("Bob"), &user, &owner, NULL) == POLYGLUE_OK && user.id == 3);
    polyglue_value_clear(&owner);
    CHECK(overloads_directory_find_void(directory, &user, &owner, NULL) == POLYGLUE_OK && user.id == 1);
    polyglue_value_clear(&owner);

    CHECK(overloads_directory_count_bool(directory, 1, &count, NULL) == POLYGLUE_OK && count == 10);
    CHECK(overloads_directory_count_bool_int32(directory, 1, 4, &count, NULL) == POLYGLUE_OK && count == 4);

    CHECK(overloads_directory_tag_small(directory, 5, &tag, &owner, NULL) == POLYGLUE_OK);
    check_tag(tag, &owner, "small");
    CHECK(overloads_directory_tag_int64(directory, INT64_C(5), &tag, &owner, NULL) == POLYGLUE_OK);
    check_tag(tag, &owner, "large");

    CHECK(polyglue_provider_release(directory, NULL) == POLYGLUE_OK);
    puts("C overloads passed");
    return 0;
}
