#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "names.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status POLYGLUE_CALL fetch(void* cookie, uint64_t id, names_store_fetch_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const names_account account = {id, {(const uint8_t*)"Ana", 3}};
    return submit(resultCookie, account);
}

static polyglue_status POLYGLUE_CALL availability(void* cookie, names_availability* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = NAMES_AVAILABILITY_ON;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL entry(void* cookie, uint64_t id, names_store_entry_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const names_entry result = {.tag = 0, .payload.account = {id, {(const uint8_t*)"Bo", 2}}};
    return submit(resultCookie, result);
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, names_entry value, names_store_echo_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, value);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* An explicit C name replaces the derived stem of a type, field, enum value, operation or constant. */
int main(void) {
    static const names_store_table table = {{POLYGLUE_ABI_VERSION, sizeof(names_store_table)}, fetch, availability, entry, echo};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    names_account_owned account = {0, POLYGLUE_TOKEN_INIT};
    names_availability current = NAMES_AVAILABILITY_PAUSED;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(names_store_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    CHECK(names_store_fetch(owner, 9, &account, NULL) == POLYGLUE_OK && account.accountId == 9);
    names_account_owned_clear(&account);
    CHECK(names_store_availability(owner, &current, NULL) == POLYGLUE_OK && current == NAMES_AVAILABILITY_ON && NAMES_LIMIT == 4);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C names passed");
    return 0;
}
