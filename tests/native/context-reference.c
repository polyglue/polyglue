#include <polyglue/abi.h>
#include <stdlib.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static int destructions = 0;

static void PG_CALL destroy_provider(void* cookie) {
    (void)cookie;
    ++destructions;
}

static pg_status create(pg_token scope, pg_token* owner) {
    static const pg_abi_header table = {PG_ABI_VERSION, sizeof(pg_abi_header)};
    const pg_contract_id contract = {{7}};
    const pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, NULL, destroy_provider};
    return pg_provider_create(scope, &descriptor, owner);
}

int main(void) {
    pg_token control = {0};
    pg_token reference = {0};
    pg_token peer = {0};
    pg_token owner = {0};
    pg_token late = {0};

    CHECK(pg_context_open(&control) == PG_OK);
    CHECK(pg_context_reference(control, &reference) == PG_OK);
    CHECK(create(reference, &owner) == PG_OK && owner.context == control.context);
    CHECK(pg_context_reference(owner, &peer) == PG_OK && peer.context == control.context);
    CHECK(pg_context_reference(control, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_context_close(reference) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_context_reference_release(owner) == PG_WRONG_HANDLE_KIND);

    CHECK(pg_provider_release(owner) == PG_OK && destructions == 1);
    CHECK(pg_context_close(control) == PG_DRAIN_PENDING);
    CHECK(create(peer, &late) == PG_CLOSED_CONTEXT);
    CHECK(pg_context_reference(peer, &late) == PG_CLOSED_CONTEXT);
    CHECK(pg_context_release(control) == PG_DRAIN_PENDING);

    CHECK(pg_context_reference_release(reference) == PG_OK);
    CHECK(pg_context_reference_release(reference) == PG_STALE_HANDLE);
    CHECK(pg_context_release(control) == PG_DRAIN_PENDING);
    CHECK(pg_context_reference_release(peer) == PG_OK);
    CHECK(pg_context_close(control) == PG_OK);
    CHECK(pg_context_release(control) == PG_OK);
    CHECK(pg_context_reference_release(peer) == PG_STALE_HANDLE);
    return 0;
}
