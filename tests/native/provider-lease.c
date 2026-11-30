#include <polyglue/abi.h>
#include <stdlib.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static int destructions = 0;
static const pg_abi_header table = {PG_ABI_VERSION, sizeof(pg_abi_header)};
static const pg_contract_id contract = {{51}};

static void PG_CALL destroy_provider(void* cookie) {
    (void)cookie;
    ++destructions;
}

static pg_status enter_and_leave(pg_token ticket) {
    pg_provider_call call = {0};
    const pg_status status = pg_provider_enter(ticket, contract, sizeof(table), &call);

    if (status == PG_OK) {
        CHECK(pg_provider_leave(call.pin) == PG_OK);
    }

    return status;
}

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};
    pg_token scoped = {0};
    pg_token once = {0};
    pg_token copy = {0};
    const pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, NULL, destroy_provider};

    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_provider_create(context, &descriptor, &owner) == PG_OK);
    CHECK(pg_provider_lease(owner, PG_LEASE_SCOPED, &scoped) == PG_OK);
    CHECK(pg_provider_lease(owner, PG_LEASE_ONE_SHOT, &once) == PG_OK);
    CHECK(pg_provider_lease(owner, 2u, &copy) == PG_INVALID_ARGUMENT);
    CHECK(pg_provider_lease(scoped, PG_LEASE_SCOPED, &copy) == PG_WRONG_HANDLE_KIND);

    CHECK(enter_and_leave(scoped) == PG_OK);
    CHECK(enter_and_leave(scoped) == PG_OK);
    CHECK(pg_provider_retain(scoped, &copy) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_provider_release(scoped) == PG_WRONG_HANDLE_KIND);
    CHECK(enter_and_leave(once) == PG_OK);
    CHECK(enter_and_leave(once) == PG_INVALID_STATE);

    CHECK(pg_provider_release(owner) == PG_OK && destructions == 0);
    CHECK(pg_provider_revoke(once) == PG_OK);
    CHECK(enter_and_leave(scoped) == PG_OK && destructions == 0);
    CHECK(pg_provider_revoke(scoped) == PG_OK && destructions == 1);
    CHECK(enter_and_leave(scoped) == PG_STALE_HANDLE);
    CHECK(pg_provider_revoke(scoped) == PG_STALE_HANDLE);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    return 0;
}
