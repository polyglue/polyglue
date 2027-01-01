#include <polyglue/abi.h>
#include <stdlib.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static int destructions = 0;

static void POLYGLUE_CALL destroy_provider(void* cookie) {
    (void)cookie;
    ++destructions;
}

static polyglue_status create(polyglue_token scope, polyglue_token* owner) {
    static const polyglue_abi_header table = {POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    const polyglue_contract_id contract = {{7}};
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, NULL, destroy_provider};
    return polyglue_provider_create(scope, &descriptor, owner, NULL);
}

int main(void) {
    polyglue_token control = POLYGLUE_TOKEN_INIT;
    polyglue_token reference = POLYGLUE_TOKEN_INIT;
    polyglue_token peer = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token late = POLYGLUE_TOKEN_INIT;

    CHECK(polyglue_context_open(NULL, &control, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_reference(control, &reference, NULL) == POLYGLUE_OK);
    CHECK(create(reference, &owner) == POLYGLUE_OK && owner.context == control.context);
    CHECK(polyglue_context_reference(owner, &peer, NULL) == POLYGLUE_OK && peer.context == control.context);
    CHECK(polyglue_context_reference(control, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_context_close(reference, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(polyglue_context_reference_release(owner, NULL) == POLYGLUE_WRONG_HANDLE_KIND);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK && destructions == 1);
    CHECK(polyglue_context_close(control, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(create(peer, &late) == POLYGLUE_CLOSED_CONTEXT);
    CHECK(polyglue_context_reference(peer, &late, NULL) == POLYGLUE_CLOSED_CONTEXT);
    CHECK(polyglue_context_release(control, NULL) == POLYGLUE_DRAIN_PENDING);

    CHECK(polyglue_context_reference_release(reference, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_reference_release(reference, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_release(control, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_context_reference_release(peer, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(control, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(control, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_reference_release(peer, NULL) == POLYGLUE_STALE_HANDLE);
    return 0;
}
