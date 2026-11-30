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

static polyglue_status POLYGLUE_CALL submit_user(uint64_t id, polyglue_submit_polyglue_overloads_call_directory_find_uint64 submit, void *result_cookie) {
    const polyglue_overloads_value_user user = {id, {(const uint8_t *)"Ana", 3}};
    return submit(result_cookie, user);
}

static polyglue_status POLYGLUE_CALL find_id(void *cookie, uint64_t id, polyglue_submit_polyglue_overloads_call_directory_find_uint64 submit, void *result_cookie) {
    (void)cookie;
    return submit_user(id, submit, result_cookie);
}

static polyglue_status POLYGLUE_CALL find_name(void *cookie, polyglue_bytes_view name, polyglue_submit_polyglue_overloads_call_directory_find_string submit, void *result_cookie) {
    (void)cookie;
    return submit_user(name.size, submit, result_cookie);
}

static polyglue_status POLYGLUE_CALL find_first(void *cookie, polyglue_submit_polyglue_overloads_call_directory_find_void submit, void *result_cookie) {
    (void)cookie;
    return submit_user(1, submit, result_cookie);
}

static polyglue_status POLYGLUE_CALL count_active(void *cookie, uint8_t active, int32_t *result) {
    (void)cookie;
    *result = active ? 10 : 0;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL count_limited(void *cookie, uint8_t active, int32_t limit, int32_t *result) {
    (void)cookie;
    *result = active ? limit : 0;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL tag_text(int64_t value, polyglue_submit_polyglue_overloads_call_directory_tag_small submit, void *result_cookie) {
    const polyglue_bytes_view view = {(const uint8_t *)(value > 100 ? "large" : "small"), 5};
    return submit(result_cookie, view);
}

static polyglue_status POLYGLUE_CALL tag_small(void *cookie, int32_t value, polyglue_submit_polyglue_overloads_call_directory_tag_small submit, void *result_cookie) {
    (void)cookie;
    return tag_text(value, submit, result_cookie);
}

static polyglue_status POLYGLUE_CALL tag_large(void *cookie, int64_t value, polyglue_submit_polyglue_overloads_call_directory_tag_int64 submit, void *result_cookie) {
    (void)cookie;
    return tag_text(value, submit, result_cookie);
}

static void POLYGLUE_CALL destroy(void *cookie) {
    (void)cookie;
}

/* Each overload has its own C symbol derived from its argument types, unless an explicit C name chooses one. */
int main(void) {
    static const polyglue_overloads_interface_directory_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_overloads_interface_directory_table)}, find_id, find_name, find_first, count_active, count_limited, tag_small, tag_large};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_owned_polyglue_overloads_value_user user = {0, {{0, 0}, 0, 0}};
    int32_t count = 0;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_overloads_interface_directory_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    CHECK(polyglue_overloads_call_directory_find_uint64(owner, 7, &user) == POLYGLUE_OK && user.id == 7);
    polyglue_owned_polyglue_overloads_value_user_clear(&user);
    const polyglue_bytes_view name = {(const uint8_t *)"Bob", 3};
    CHECK(polyglue_overloads_call_directory_find_string(owner, name, &user) == POLYGLUE_OK && user.id == 3);
    polyglue_owned_polyglue_overloads_value_user_clear(&user);
    CHECK(polyglue_overloads_call_directory_find_void(owner, &user) == POLYGLUE_OK && user.id == 1);
    polyglue_owned_polyglue_overloads_value_user_clear(&user);

    CHECK(polyglue_overloads_call_directory_count_bool(owner, 1, &count) == POLYGLUE_OK && count == 10);
    CHECK(polyglue_overloads_call_directory_count_bool_int32(owner, 1, 4, &count) == POLYGLUE_OK && count == 4);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C overloads passed");
    return 0;
}
