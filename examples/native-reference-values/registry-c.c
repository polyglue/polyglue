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

static polyglue_token greeter = {{0, 0}, 0, 0};
static int greetersDestroyed = 0;

static polyglue_status POLYGLUE_CALL greet(void* cookie, polyglue_bytes_view name, polyglue_submit_polyglue_registry_call_greeter_greet submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name);
}

static polyglue_status POLYGLUE_CALL find(void* cookie, polyglue_bytes_view name, polyglue_submit_polyglue_registry_call_registry_find submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? polyglue_registry_optional_interface_greeter_some(greeter) : polyglue_registry_optional_interface_greeter_none());
}

static polyglue_status POLYGLUE_CALL load(void* cookie, polyglue_bytes_view name, polyglue_submit_polyglue_registry_call_registry_load submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? polyglue_registry_result_17_interface_greeter_enum_failure_success(greeter) : polyglue_registry_result_17_interface_greeter_enum_failure_failure(POLYGLUE_REGISTRY_ENUM_FAILURE_MISSING));
}

static polyglue_status POLYGLUE_CALL keep(void* cookie, polyglue_registry_optional_interface_greeter value, uint8_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = (uint8_t)value.present;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_registry_value_slot slot, polyglue_submit_polyglue_registry_call_registry_echo submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, slot);
}

static polyglue_status POLYGLUE_CALL all(void* cookie, polyglue_submit_polyglue_registry_call_registry_all submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_token items[2] = {greeter, greeter};
    const polyglue_registry_list_interface_greeter list = {items, 2};
    (void)cookie;
    return submit(resultCookie, list);
}

static polyglue_status POLYGLUE_CALL wrap(void* cookie, polyglue_registry_optional_value_slot slot, polyglue_submit_polyglue_registry_call_registry_wrap submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, slot);
}

static polyglue_status POLYGLUE_CALL count(void* cookie, polyglue_registry_list_interface_greeter greeters, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = (int32_t)greeters.count;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_greeter(void* cookie) {
    (void)cookie;
    ++greetersDestroyed;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* Optional, Result and list wrappers retain each returned reference, so the caller releases every owner it receives. */
int main(void) {
    static const polyglue_registry_interface_greeter_table greeterTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_registry_interface_greeter_table)}, greet};
    static const polyglue_registry_interface_registry_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_registry_interface_registry_table)}, find, load, keep, echo, all, count, wrap};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    const polyglue_bytes_view hello = {(const uint8_t*)"hello", 5};
    const polyglue_bytes_view other = {(const uint8_t*)"x", 1};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_registry_interface_greeter_bind(context, &greeterTable, NULL, destroy_greeter, &greeter) == POLYGLUE_OK);
    CHECK(polyglue_registry_interface_registry_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    polyglue_owned_polyglue_registry_optional_interface_greeter found = {0, 0, {{0, 0}, 0, 0}};
    CHECK(polyglue_registry_call_registry_find(owner, hello, &found, NULL) == POLYGLUE_OK && found.present == 1);
    polyglue_token text = {{0, 0}, 0, 0};
    CHECK(polyglue_registry_call_greeter_greet(found.value, hello, &text, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&text);
    polyglue_owned_polyglue_registry_optional_interface_greeter_clear(&found);
    CHECK(polyglue_registry_call_registry_find(owner, other, &found, NULL) == POLYGLUE_OK && found.present == 0);
    polyglue_owned_polyglue_registry_optional_interface_greeter_clear(&found);

    polyglue_owned_polyglue_registry_result_17_interface_greeter_enum_failure loaded = {0, 0, {{{0, 0}, 0, 0}}};
    CHECK(polyglue_registry_call_registry_load(owner, other, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 1 && loaded.payload.failure == POLYGLUE_REGISTRY_ENUM_FAILURE_MISSING);
    polyglue_owned_polyglue_registry_result_17_interface_greeter_enum_failure_clear(&loaded);
    CHECK(polyglue_registry_call_registry_load(owner, hello, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 0);
    polyglue_owned_polyglue_registry_result_17_interface_greeter_enum_failure_clear(&loaded);

    uint8_t kept = 0;
    CHECK(polyglue_registry_call_registry_keep(owner, polyglue_registry_optional_interface_greeter_some(greeter), &kept, NULL) == POLYGLUE_OK && kept == 1);
    const polyglue_token invalid[1] = {{{0, 0}, 0, 0}};
    int32_t total = 0;
    const polyglue_registry_list_interface_greeter rejected = {invalid, 1};
    CHECK(polyglue_registry_call_registry_count(owner, rejected, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_owned_polyglue_registry_list_interface_greeter listed = {NULL, 0};
    CHECK(polyglue_registry_call_registry_all(owner, &listed, NULL) == POLYGLUE_OK && listed.count == 2);
    const polyglue_registry_list_interface_greeter view = {listed.items, listed.count};
    CHECK(polyglue_registry_call_registry_count(owner, view, &total, NULL) == POLYGLUE_OK && total == 2);
    polyglue_owned_polyglue_registry_list_interface_greeter_clear(&listed);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_provider_release(greeter) == POLYGLUE_OK && greetersDestroyed == 1);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C reference values passed");
    return 0;
}
