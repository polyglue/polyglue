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
    pg_token context;
    int calls;
    int destructions;
} provider_state;

typedef struct {
    pg_abi_header header;
    pg_status(PG_CALL* read)(void* cookie, int32_t argument, int32_t* out);
} number_provider;

_Static_assert(sizeof(pg_status) == 4, "Status must have a fixed width");
_Static_assert(sizeof(pg_token) == 32, "Token must consist of four uint64_t fields");
_Static_assert(offsetof(number_provider, header) == 0, "The header must be the first member");

static pg_status PG_CALL read_number(void* cookie, int32_t argument, int32_t* out) {
    provider_state* state = cookie;
    ++state->calls;
    *out = 0;

    if (argument < 0) {
        return PG_PROVIDER_FAILED;
    }

    *out = argument;
    return PG_OK;
}

static void PG_CALL destroy_provider(void* cookie) {
    provider_state* state = cookie;
    CHECK(pg_context_close(state->context) == PG_DRAIN_PENDING);
    ++state->destructions;
}

int main(void) {
    provider_state state = {0};
    pg_token owner = {0};
    pg_token second = {0};
    const number_provider table = {{PG_ABI_VERSION, sizeof(number_provider)}, read_number};
    const pg_contract_id contract = {{42}};
    const pg_contract_id wrong_contract = {{9}};
    int32_t result = 0;

    CHECK(pg_context_open(NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_context_open(&state.context) == PG_OK);
    CHECK(pg_context_release(state.context) == PG_INVALID_STATE);

    pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table.header, &state, destroy_provider};

    CHECK(pg_provider_create(state.context, NULL, &owner) == PG_INVALID_DESCRIPTOR);
    CHECK(owner.ticket == 0);
    descriptor.header.abi_version += 1;
    CHECK(pg_provider_create(state.context, &descriptor, &owner) == PG_INCOMPATIBLE_ABI);
    CHECK(state.destructions == 0);
    descriptor.header.abi_version = PG_ABI_VERSION;

    CHECK(pg_provider_create(state.context, &descriptor, &owner) == PG_OK);
    CHECK(pg_provider_retain(owner, &second) == PG_OK);
    CHECK(owner.ticket != second.ticket);

    pg_token wrong_origin = owner;
    wrong_origin.origin[0] ^= UINT64_C(1);
    CHECK(pg_provider_release(wrong_origin) == PG_INVALID_ORIGIN);

    pg_token other_context = {0};
    CHECK(pg_context_open(&other_context) == PG_OK);
    pg_token wrong_context = owner;
    wrong_context.context = other_context.context;
    CHECK(pg_provider_release(wrong_context) == PG_STALE_HANDLE);
    CHECK(pg_context_close(other_context) == PG_OK);
    CHECK(pg_context_release(other_context) == PG_OK);

    pg_provider_call call = {0};
    CHECK(pg_provider_enter(owner, wrong_contract, sizeof(table), &call) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(call.pin.ticket == 0 && call.table == NULL);
    CHECK(pg_provider_enter(owner, contract, sizeof(pg_abi_header), &call) == PG_INCOMPATIBLE_ABI);
    CHECK(pg_provider_enter(owner, contract, sizeof(table), &call) == PG_OK);
    const number_provider* typed = (const number_provider*)call.table;
    CHECK(typed->read(call.cookie, -1, &result) == PG_PROVIDER_FAILED && result == 0);
    CHECK(pg_provider_release(call.pin) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_STALE_HANDLE);

    CHECK(pg_context_close(state.context) == PG_DRAIN_PENDING);
    CHECK(pg_provider_release(second) == PG_OK);
    CHECK(state.destructions == 0);
    pg_provider_call rejected = {0};
    CHECK(pg_provider_enter(second, contract, sizeof(table), &rejected) == PG_STALE_HANDLE);
    CHECK(typed->read(call.cookie, 17, &result) == PG_OK && result == 17);
    CHECK(pg_provider_leave(call.pin) == PG_OK);
    CHECK(pg_provider_leave(call.pin) == PG_STALE_HANDLE);
    CHECK(state.calls == 2 && state.destructions == 1);
    CHECK(pg_context_close(state.context) == PG_OK);
    CHECK(pg_context_release(state.context) == PG_OK);
    CHECK(pg_context_close(state.context) == PG_STALE_HANDLE);
    return 0;
}
