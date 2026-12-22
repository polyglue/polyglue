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
    polyglue_abi_header header;
    polyglue_status(POLYGLUE_CALL* name)(void* cookie, int32_t* out);
} base_table;

typedef struct {
    polyglue_abi_header header;
    base_table base;
    polyglue_status(POLYGLUE_CALL* age)(void* cookie, int32_t* out);
} derived_table;

static polyglue_status POLYGLUE_CALL read_name(void* cookie, int32_t* out) {
    (void)cookie;
    *out = 7;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL read_age(void* cookie, int32_t* out) {
    (void)cookie;
    *out = 9;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_provider(void* cookie) {
    ++*(int*)cookie;
}

static polyglue_status create(polyglue_token context, const polyglue_provider_view* views, uint32_t count, const derived_table* table, int* destroyed, polyglue_token* owner) {
    const polyglue_contract_id contract = {{2}};
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table->header, destroyed, destroy_provider, count, views};
    return polyglue_provider_create(context, &descriptor, owner, NULL);
}

/* A derived provider is entered through its own table or an advertised base view, and only an advertised view passes the support check. */
int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    int destroyed = 0;
    int32_t value = 0;
    const derived_table table = {{POLYGLUE_ABI_VERSION, sizeof(derived_table)}, {{POLYGLUE_ABI_VERSION, sizeof(base_table)}, read_name}, read_age};
    const polyglue_contract_id base = {{1}};
    const polyglue_contract_id derived = {{2}};
    const polyglue_contract_id unrelated = {{3}};
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);

    {
        polyglue_provider_view views[1] = {{base, &table.base.header}};
        CHECK(create(context, views, 1, &table, &destroyed, &owner) == POLYGLUE_OK);
        views[0].table = NULL;
    }

    polyglue_provider_call call = {POLYGLUE_TOKEN_INIT, NULL, NULL};
    CHECK(polyglue_provider_enter(owner, base, sizeof(base_table), &call, NULL) == POLYGLUE_OK);
    CHECK(call.table == &table.base.header && call.cookie == &destroyed);
    CHECK(((const base_table*)call.table)->name(call.cookie, &value) == POLYGLUE_OK && value == 7);
    CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_OK);

    CHECK(polyglue_provider_enter(owner, derived, sizeof(derived_table), &call, NULL) == POLYGLUE_OK);
    CHECK(call.table == &table.header && ((const derived_table*)call.table)->age(call.cookie, &value) == POLYGLUE_OK && value == 9);
    CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_OK);

    CHECK(polyglue_provider_supports(owner, base, sizeof(base_table), NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_supports(owner, derived, sizeof(derived_table), NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_supports(owner, unrelated, sizeof(base_table), NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(polyglue_provider_supports(owner, base, sizeof(derived_table), NULL) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(polyglue_provider_enter(owner, base, sizeof(derived_table), &call, NULL) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK && destroyed == 1);
    CHECK(polyglue_provider_supports(owner, base, sizeof(base_table), NULL) == POLYGLUE_STALE_HANDLE);

    const polyglue_provider_view missing[1] = {{base, NULL}};
    CHECK(create(context, missing, 1, &table, &destroyed, &owner) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(create(context, NULL, 1, &table, &destroyed, &owner) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(create(context, missing, POLYGLUE_PROVIDER_MAX_VIEWS + 1, &table, &destroyed, &owner) == POLYGLUE_INVALID_DESCRIPTOR);

    const base_table future = {{POLYGLUE_ABI_VERSION + 1, sizeof(base_table)}, read_name};
    const polyglue_provider_view incompatible[1] = {{base, &future.header}};
    CHECK(create(context, incompatible, 1, &table, &destroyed, &owner) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(destroyed == 1);

    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    return 0;
}
