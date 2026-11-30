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

static pg_token greeter = {{0, 0}, 0, 0};
static int greeters_destroyed = 0;

static pg_status PG_CALL greet(void *cookie, pg_bytes_view name, polyglue_submit_pg_registry_call_greeter_greet submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, name);
}

static pg_status PG_CALL find(void *cookie, pg_bytes_view name, polyglue_submit_pg_registry_call_registry_find submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, name.size == 5 ? pg_registry_optional_interface_greeter_some(greeter) : pg_registry_optional_interface_greeter_none());
}

static pg_status PG_CALL load(void *cookie, pg_bytes_view name, polyglue_submit_pg_registry_call_registry_load submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, name.size == 5 ? pg_registry_result_17_interface_greeter_enum_failure_success(greeter) : pg_registry_result_17_interface_greeter_enum_failure_failure(PG_REGISTRY_ENUM_FAILURE_MISSING));
}

static pg_status PG_CALL keep(void *cookie, pg_registry_optional_interface_greeter value, uint8_t *result) {
    (void)cookie;
    *result = (uint8_t)value.present;
    return PG_OK;
}

static pg_status PG_CALL echo(void *cookie, pg_registry_value_slot slot, polyglue_submit_pg_registry_call_registry_echo submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, slot);
}

static pg_status PG_CALL all(void *cookie, polyglue_submit_pg_registry_call_registry_all submit, void *result_cookie) {
    const pg_token items[2] = {greeter, greeter};
    const pg_registry_list_interface_greeter list = {items, 2};
    (void)cookie;
    return submit(result_cookie, list);
}

static pg_status PG_CALL wrap(void *cookie, pg_registry_optional_value_slot slot, polyglue_submit_pg_registry_call_registry_wrap submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, slot);
}

static pg_status PG_CALL count(void *cookie, pg_registry_list_interface_greeter greeters, int32_t *result) {
    (void)cookie;
    *result = (int32_t)greeters.count;
    return PG_OK;
}

static void PG_CALL destroy_greeter(void *cookie) {
    (void)cookie;
    ++greeters_destroyed;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

/* Optional, Result and list wrappers retain each returned reference, so the caller releases every owner it receives. */
int main(void) {
    static const pg_registry_interface_greeter_table greeter_table = {{PG_ABI_VERSION, sizeof(pg_registry_interface_greeter_table)}, greet};
    static const pg_registry_interface_registry_table table = {{PG_ABI_VERSION, sizeof(pg_registry_interface_registry_table)}, find, load, keep, echo, all, count, wrap};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    const pg_bytes_view hello = {(const uint8_t *)"hello", 5};
    const pg_bytes_view other = {(const uint8_t *)"x", 1};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_registry_interface_greeter_bind(context, &greeter_table, NULL, destroy_greeter, &greeter) == PG_OK);
    CHECK(pg_registry_interface_registry_bind(context, &table, NULL, destroy, &owner) == PG_OK);

    polyglue_owned_pg_registry_optional_interface_greeter found = {0, 0, {{0, 0}, 0, 0}};
    CHECK(pg_registry_call_registry_find(owner, hello, &found) == PG_OK && found.present == 1);
    pg_token text = {{0, 0}, 0, 0};
    CHECK(pg_registry_call_greeter_greet(found.value, hello, &text) == PG_OK);
    pg_value_clear(&text);
    polyglue_owned_pg_registry_optional_interface_greeter_clear(&found);
    CHECK(pg_registry_call_registry_find(owner, other, &found) == PG_OK && found.present == 0);
    polyglue_owned_pg_registry_optional_interface_greeter_clear(&found);

    polyglue_owned_pg_registry_result_17_interface_greeter_enum_failure loaded = {0, 0, {{{0, 0}, 0, 0}}};
    CHECK(pg_registry_call_registry_load(owner, other, &loaded) == PG_OK && loaded.tag == 1 && loaded.payload.failure == PG_REGISTRY_ENUM_FAILURE_MISSING);
    polyglue_owned_pg_registry_result_17_interface_greeter_enum_failure_clear(&loaded);
    CHECK(pg_registry_call_registry_load(owner, hello, &loaded) == PG_OK && loaded.tag == 0);
    polyglue_owned_pg_registry_result_17_interface_greeter_enum_failure_clear(&loaded);

    uint8_t kept = 0;
    CHECK(pg_registry_call_registry_keep(owner, pg_registry_optional_interface_greeter_some(greeter), &kept) == PG_OK && kept == 1);
    const pg_token invalid[1] = {{{0, 0}, 0, 0}};
    int32_t total = 0;
    const pg_registry_list_interface_greeter rejected = {invalid, 1};
    CHECK(pg_registry_call_registry_count(owner, rejected, &total) == PG_INVALID_ARGUMENT);

    polyglue_owned_pg_registry_list_interface_greeter listed = {NULL, 0};
    CHECK(pg_registry_call_registry_all(owner, &listed) == PG_OK && listed.count == 2);
    const pg_registry_list_interface_greeter view = {listed.items, listed.count};
    CHECK(pg_registry_call_registry_count(owner, view, &total) == PG_OK && total == 2);
    polyglue_owned_pg_registry_list_interface_greeter_clear(&listed);

    CHECK(pg_provider_release(owner) == PG_OK && pg_provider_release(greeter) == PG_OK && greeters_destroyed == 1);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C reference values passed");
    return 0;
}
