#include <polyglue/abi.h>
#include <stdlib.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static int destructions = 0;
static const polyglue_abi_header table = {POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
static const polyglue_contract_id contract = {{51}};

static void POLYGLUE_CALL destroy_provider(void* cookie) {
    (void)cookie;
    ++destructions;
}

static polyglue_status enter_and_leave(polyglue_token ticket) {
    polyglue_provider_call call = {0};
    const polyglue_status status = polyglue_provider_enter(ticket, contract, sizeof(table), &call, NULL);

    if (status == POLYGLUE_OK) {
        CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_OK);
    }

    return status;
}

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token scoped = POLYGLUE_TOKEN_INIT;
    polyglue_token once = POLYGLUE_TOKEN_INIT;
    polyglue_token copy = POLYGLUE_TOKEN_INIT;
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, NULL, destroy_provider};

    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_create(context, &descriptor, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_lease(owner, POLYGLUE_LEASE_SCOPED, &scoped, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_lease(owner, POLYGLUE_LEASE_ONE_SHOT, &once, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_lease(owner, 2u, &copy, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_provider_lease(scoped, POLYGLUE_LEASE_SCOPED, &copy, NULL) == POLYGLUE_WRONG_HANDLE_KIND);

    CHECK(enter_and_leave(scoped) == POLYGLUE_OK);
    CHECK(enter_and_leave(scoped) == POLYGLUE_OK);
    CHECK(polyglue_provider_retain(scoped, &copy, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(polyglue_provider_release(scoped, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(enter_and_leave(once) == POLYGLUE_OK);
    CHECK(enter_and_leave(once) == POLYGLUE_INVALID_STATE);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK && destructions == 0);
    CHECK(polyglue_provider_revoke(once, NULL) == POLYGLUE_OK);
    CHECK(enter_and_leave(scoped) == POLYGLUE_OK && destructions == 0);
    CHECK(polyglue_provider_revoke(scoped, NULL) == POLYGLUE_OK && destructions == 1);
    CHECK(enter_and_leave(scoped) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_provider_revoke(scoped, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
    return 0;
}
