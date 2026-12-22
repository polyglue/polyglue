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
    polyglue_token context;
    int calls;
    int destructions;
} provider_state;

typedef struct {
    polyglue_abi_header header;
    polyglue_status(POLYGLUE_CALL* read)(void* cookie, int32_t argument, int32_t* out);
} number_provider;

_Static_assert(sizeof(polyglue_status) == 4, "Status must have a fixed width");
_Static_assert(sizeof(polyglue_token) == 32, "Token must consist of four uint64_t fields");
_Static_assert(offsetof(number_provider, header) == 0, "The header must be the first member");

static polyglue_status POLYGLUE_CALL read_number(void* cookie, int32_t argument, int32_t* out) {
    provider_state* state = cookie;
    ++state->calls;
    *out = 0;

    if (argument < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    *out = argument;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_provider(void* cookie) {
    provider_state* state = cookie;
    CHECK(polyglue_context_close(state->context, NULL) == POLYGLUE_DRAIN_PENDING);
    ++state->destructions;
}

int main(void) {
    provider_state state = {0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token second = POLYGLUE_TOKEN_INIT;
    const number_provider table = {{POLYGLUE_ABI_VERSION, sizeof(number_provider)}, read_number};
    const polyglue_contract_id contract = {{42}};
    const polyglue_contract_id wrongContract = {{9}};
    int32_t result = 0;

    CHECK(polyglue_context_open(NULL, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_context_open(NULL, &state.context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(state.context, NULL) == POLYGLUE_INVALID_STATE);

    polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, &state, destroy_provider};

    CHECK(polyglue_provider_create(state.context, NULL, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(owner.ticket == 0);
    descriptor.header.abiVersion += 1;
    CHECK(polyglue_provider_create(state.context, &descriptor, &owner, NULL) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(state.destructions == 0);
    descriptor.header.abiVersion = POLYGLUE_ABI_VERSION;

    CHECK(polyglue_provider_create(state.context, &descriptor, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_retain(owner, &second, NULL) == POLYGLUE_OK);
    CHECK(owner.ticket != second.ticket);

    polyglue_token wrongOrigin = owner;
    wrongOrigin.origin[0] ^= UINT64_C(1);
    CHECK(polyglue_provider_release(wrongOrigin, NULL) == POLYGLUE_INVALID_ORIGIN);

    polyglue_token otherContext = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &otherContext, NULL) == POLYGLUE_OK);
    polyglue_token wrongContext = owner;
    wrongContext.context = otherContext.context;
    CHECK(polyglue_provider_release(wrongContext, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_close(otherContext, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(otherContext, NULL) == POLYGLUE_OK);

    polyglue_provider_call call = {0};
    CHECK(polyglue_provider_enter(owner, wrongContract, sizeof(table), &call, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(call.pin.ticket == 0 && call.table == NULL);
    CHECK(polyglue_provider_enter(owner, contract, sizeof(polyglue_abi_header), &call, NULL) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, NULL) == POLYGLUE_OK);
    const number_provider* typed = (const number_provider*)call.table;
    CHECK(typed->read(call.cookie, -1, &result) == POLYGLUE_PROVIDER_FAILED && result == 0);
    CHECK(polyglue_provider_release(call.pin, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_STALE_HANDLE);

    CHECK(polyglue_context_close(state.context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_provider_release(second, NULL) == POLYGLUE_OK);
    CHECK(state.destructions == 0);
    polyglue_provider_call rejected = {0};
    CHECK(polyglue_provider_enter(second, contract, sizeof(table), &rejected, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(typed->read(call.cookie, 17, &result) == POLYGLUE_OK && result == 17);
    CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(state.calls == 2 && state.destructions == 1);
    CHECK(polyglue_context_close(state.context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(state.context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(state.context, NULL) == POLYGLUE_STALE_HANDLE);
    return 0;
}
