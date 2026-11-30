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

static pg_status PG_CALL fetch(void *cookie, uint64_t id, polyglue_submit_pg_names_call_store_fetch submit, void *result_cookie) {
    (void)cookie;
    const pg_names_value_account account = {id, {(const uint8_t *)"Ana", 3}};
    return submit(result_cookie, account);
}

static pg_status PG_CALL mode(void *cookie, pg_names_enum_mode *result) {
    (void)cookie;
    *result = PG_NAMES_ENUM_MODE_ON;
    return PG_OK;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

/* An explicit C name replaces the derived stem of a type, field, enum value, operation or constant. */
int main(void) {
    static const pg_names_interface_store_table table = {{PG_ABI_VERSION, sizeof(pg_names_interface_store_table)}, fetch, mode};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    polyglue_owned_pg_names_value_account account = {0, {{0, 0}, 0, 0}};
    pg_names_enum_mode current = PG_NAMES_ENUM_MODE_PAUSED;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_names_interface_store_bind(context, &table, NULL, destroy, &owner) == PG_OK);
    CHECK(pg_names_call_store_fetch(owner, 9, &account) == PG_OK && account.user_id == 9);
    polyglue_owned_pg_names_value_account_clear(&account);
    CHECK(pg_names_call_store_mode(owner, &current) == PG_OK && current == PG_NAMES_ENUM_MODE_ON && PG_NAMES_LIMIT == 4);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C names passed");
    return 0;
}
