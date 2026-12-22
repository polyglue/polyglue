#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "registry.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token greeter = POLYGLUE_TOKEN_INIT;
static int greetersDestroyed = 0;

static polyglue_status POLYGLUE_CALL greet(void* cookie, polyglue_bytes_view name, registry_greeter_greet_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name);
}

static polyglue_status POLYGLUE_CALL find(void* cookie, polyglue_bytes_view name, registry_registry_find_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? registry_optional_greeter_some(greeter) : registry_optional_greeter_none());
}

static polyglue_status POLYGLUE_CALL load(void* cookie, polyglue_bytes_view name, registry_registry_load_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? registry_result_7_greeter_failure_success(greeter) : registry_result_7_greeter_failure_failure(REGISTRY_FAILURE_MISSING));
}

static polyglue_status POLYGLUE_CALL keep(void* cookie, registry_optional_greeter value, uint8_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = (uint8_t)value.present;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, registry_slot slot, registry_registry_echo_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, slot);
}

static polyglue_status POLYGLUE_CALL all(void* cookie, registry_registry_all_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_token items[2] = {greeter, greeter};
    const registry_list_greeter list = {items, 2};
    (void)cookie;
    return submit(resultCookie, list);
}

static polyglue_status POLYGLUE_CALL wrap(void* cookie, registry_optional_slot slot, registry_registry_wrap_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, slot);
}

static polyglue_status POLYGLUE_CALL count(void* cookie, registry_list_greeter greeters, int32_t* result, polyglue_error_details** details) {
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
    static const registry_greeter_table greeterTable = {{POLYGLUE_ABI_VERSION, sizeof(registry_greeter_table)}, greet};
    static const registry_registry_table table = {{POLYGLUE_ABI_VERSION, sizeof(registry_registry_table)}, find, load, keep, echo, all, count, wrap};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_bytes_view hello = {(const uint8_t*)"hello", 5};
    const polyglue_bytes_view other = {(const uint8_t*)"x", 1};
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(registry_greeter_bind(context, &greeterTable, NULL, destroy_greeter, &greeter) == POLYGLUE_OK);
    CHECK(registry_registry_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    registry_optional_greeter_owned found = {0, 0, POLYGLUE_TOKEN_INIT};
    CHECK(registry_registry_find(owner, hello, &found, NULL) == POLYGLUE_OK && found.present == 1);
    polyglue_token text = POLYGLUE_TOKEN_INIT;
    CHECK(registry_greeter_greet(found.value, hello, &text, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&text);
    registry_optional_greeter_owned_clear(&found);
    CHECK(registry_registry_find(owner, other, &found, NULL) == POLYGLUE_OK && found.present == 0);
    registry_optional_greeter_owned_clear(&found);

    registry_result_7_greeter_failure_owned loaded = {0, 0, {POLYGLUE_TOKEN_INIT}};
    CHECK(registry_registry_load(owner, other, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 1 && loaded.payload.failure == REGISTRY_FAILURE_MISSING);
    registry_result_7_greeter_failure_owned_clear(&loaded);
    CHECK(registry_registry_load(owner, hello, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 0);
    registry_result_7_greeter_failure_owned_clear(&loaded);

    uint8_t kept = 0;
    CHECK(registry_registry_keep(owner, registry_optional_greeter_some(greeter), &kept, NULL) == POLYGLUE_OK && kept == 1);
    const polyglue_token invalid[1] = {POLYGLUE_TOKEN_INIT};
    int32_t total = 0;
    const registry_list_greeter rejected = {invalid, 1};
    CHECK(registry_registry_count(owner, rejected, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    registry_list_greeter_owned listed = {NULL, 0};
    CHECK(registry_registry_all(owner, &listed, NULL) == POLYGLUE_OK && listed.count == 2);
    const registry_list_greeter view = {listed.items, listed.count};
    CHECK(registry_registry_count(owner, view, &total, NULL) == POLYGLUE_OK && total == 2);
    registry_list_greeter_owned_clear(&listed);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK && polyglue_provider_release(greeter, NULL) == POLYGLUE_OK && greetersDestroyed == 1);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C reference values passed");
    return 0;
}
