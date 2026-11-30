#include <polyglue/abi.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

typedef struct {
    pg_abi_header header;
    pg_status(PG_CALL* name)(void* cookie, int32_t* out);
} base_table;

typedef struct {
    pg_abi_header header;
    base_table base;
    pg_status(PG_CALL* age)(void* cookie, int32_t* out);
} derived_table;

static pg_status PG_CALL read_name(void* cookie, int32_t* out) {
    (void)cookie;
    *out = 7;
    return PG_OK;
}

static pg_status PG_CALL read_age(void* cookie, int32_t* out) {
    (void)cookie;
    *out = 9;
    return PG_OK;
}

static void PG_CALL destroy_provider(void* cookie) {
    ++*(int*)cookie;
}

static pg_status create(pg_token context, const pg_provider_view* views, uint32_t count, const derived_table* table, int* destroyed, pg_token* owner) {
    const pg_contract_id contract = {{2}};
    const pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table->header, destroyed, destroy_provider, count, views};
    return pg_provider_create(context, &descriptor, owner);
}

/* A derived provider is entered through its own table or an advertised base view, and only an advertised view passes the support check. */
int main(void) {
    pg_token context = {0};
    pg_token owner = {0};
    int destroyed = 0;
    int32_t value = 0;
    const derived_table table = {{PG_ABI_VERSION, sizeof(derived_table)}, {{PG_ABI_VERSION, sizeof(base_table)}, read_name}, read_age};
    const pg_contract_id base = {{1}};
    const pg_contract_id derived = {{2}};
    const pg_contract_id unrelated = {{3}};
    CHECK(pg_context_open(&context) == PG_OK);

    {
        pg_provider_view views[1] = {{base, &table.base.header}};
        CHECK(create(context, views, 1, &table, &destroyed, &owner) == PG_OK);
        views[0].table = NULL;
    }

    pg_provider_call call = {{{0, 0}, 0, 0}, NULL, NULL};
    CHECK(pg_provider_enter(owner, base, sizeof(base_table), &call) == PG_OK);
    CHECK(call.table == &table.base.header && call.cookie == &destroyed);
    CHECK(((const base_table*)call.table)->name(call.cookie, &value) == PG_OK && value == 7);
    CHECK(pg_provider_leave(call.pin) == PG_OK);

    CHECK(pg_provider_enter(owner, derived, sizeof(derived_table), &call) == PG_OK);
    CHECK(call.table == &table.header && ((const derived_table*)call.table)->age(call.cookie, &value) == PG_OK && value == 9);
    CHECK(pg_provider_leave(call.pin) == PG_OK);

    CHECK(pg_provider_supports(owner, base, sizeof(base_table)) == PG_OK);
    CHECK(pg_provider_supports(owner, derived, sizeof(derived_table)) == PG_OK);
    CHECK(pg_provider_supports(owner, unrelated, sizeof(base_table)) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(pg_provider_supports(owner, base, sizeof(derived_table)) == PG_INCOMPATIBLE_ABI);
    CHECK(pg_provider_enter(owner, base, sizeof(derived_table), &call) == PG_INCOMPATIBLE_ABI);
    CHECK(pg_provider_release(owner) == PG_OK && destroyed == 1);
    CHECK(pg_provider_supports(owner, base, sizeof(base_table)) == PG_STALE_HANDLE);

    const pg_provider_view missing[1] = {{base, NULL}};
    CHECK(create(context, missing, 1, &table, &destroyed, &owner) == PG_INVALID_DESCRIPTOR);
    CHECK(create(context, NULL, 1, &table, &destroyed, &owner) == PG_INVALID_DESCRIPTOR);
    CHECK(create(context, missing, PG_PROVIDER_MAX_VIEWS + 1, &table, &destroyed, &owner) == PG_INVALID_DESCRIPTOR);

    const base_table future = {{PG_ABI_VERSION + 1, sizeof(base_table)}, read_name};
    const pg_provider_view incompatible[1] = {{base, &future.header}};
    CHECK(create(context, incompatible, 1, &table, &destroyed, &owner) == PG_INCOMPATIBLE_ABI);
    CHECK(destroyed == 1);

    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    return 0;
}
