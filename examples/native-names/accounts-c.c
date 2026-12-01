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

static polyglue_status POLYGLUE_CALL fetch(void* cookie, uint64_t id, polyglue_submit_polyglue_names_call_store_fetch submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const polyglue_names_value_account account = {id, {(const uint8_t*)"Ana", 3}};
    return submit(resultCookie, account);
}

static polyglue_status POLYGLUE_CALL mode(void* cookie, polyglue_names_enum_mode* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = POLYGLUE_NAMES_ENUM_MODE_ON;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* An explicit C name replaces the derived stem of a type, field, enum value, operation or constant. */
int main(void) {
    static const polyglue_names_interface_store_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_names_interface_store_table)}, fetch, mode};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_owned_polyglue_names_value_account account = {0, {{0, 0}, 0, 0}};
    polyglue_names_enum_mode current = POLYGLUE_NAMES_ENUM_MODE_PAUSED;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_names_interface_store_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    CHECK(polyglue_names_call_store_fetch(owner, 9, &account, NULL) == POLYGLUE_OK && account.accountId == 9);
    polyglue_owned_polyglue_names_value_account_clear(&account);
    CHECK(polyglue_names_call_store_mode(owner, &current, NULL) == POLYGLUE_OK && current == POLYGLUE_NAMES_ENUM_MODE_ON && POLYGLUE_NAMES_LIMIT == 4);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C names passed");
    return 0;
}
