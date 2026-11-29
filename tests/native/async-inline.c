#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

struct fixture {
    pg_token operation;
    unsigned entries;
    unsigned argument_destroys;
    unsigned payload_destroys;
    unsigned provider_destroys;
};

static const pg_abi_header table = {PG_ABI_VERSION, sizeof(pg_abi_header)};
static const pg_contract_id contract = {{11}};

static void PG_CALL destroy_arguments(void* data) {
    ++((struct fixture*)data)->argument_destroys;
}

static void PG_CALL destroy_result(void* data) {
    ++((struct fixture*)data)->payload_destroys;
}

static void PG_CALL destroy_provider(void* data) {
    ++((struct fixture*)data)->provider_destroys;
}

static pg_status PG_CALL inline_entry(const pg_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;

    CHECK(invocation->table == &table);
    CHECK(invocation->arguments == fixture);
    CHECK(fixture->operation.ticket != 0);
    CHECK(fixture->argument_destroys == 0);
    CHECK(pg_async_execution_release(invocation->execution) == PG_INVALID_STATE);

    pg_status observed = 90;
    CHECK(pg_async_observe(fixture->operation, &observed) == PG_NOT_READY && observed == 0);

    pg_async_payload payload = {fixture, destroy_result};
    CHECK(pg_async_complete(fixture->operation, contract, PG_OK, &payload) == PG_WRONG_HANDLE_KIND);
    CHECK(payload.data == fixture && fixture->payload_destroys == 0);

    pg_async_payload invalid = {fixture, NULL};
    CHECK(pg_async_complete(invocation->completion, contract, PG_OK, &invalid) == PG_INVALID_DESCRIPTOR);
    CHECK(invalid.data == fixture);

    CHECK(pg_async_complete(invocation->completion, contract, PG_OK, &payload) == PG_OK);
    CHECK(payload.data == NULL && payload.destroy == NULL);
    CHECK(pg_async_observe(fixture->operation, &observed) == PG_NOT_READY);

    pg_token retained = {{0}, 0, 0};
    CHECK(pg_async_completion_retain(invocation->completion, &retained) == PG_OK);
    CHECK(retained.ticket != invocation->completion.ticket);
    CHECK(pg_async_completion_release(invocation->completion) == PG_OK);
    CHECK(pg_async_completion_release(invocation->completion) == PG_STALE_HANDLE);

    pg_async_payload duplicate = {fixture, destroy_result};
    CHECK(pg_async_complete(retained, contract, PG_OK, &duplicate) == PG_INVALID_STATE);
    CHECK(duplicate.data == NULL && fixture->payload_destroys == 1);
    CHECK(pg_async_completion_release(retained) == PG_OK);

    pg_async_delivery delivery = {0};
    CHECK(pg_async_delivery_claim(fixture->operation, contract, &delivery) == PG_OK);
    CHECK(delivery.status == PG_OK && delivery.data == fixture);
    CHECK(pg_async_delivery_claim(fixture->operation, contract, &delivery) == PG_INVALID_ARGUMENT);
    CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_OK);
    CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_INVALID_STATE);
    CHECK(pg_async_cancel(fixture->operation) == PG_OK);
    CHECK(pg_async_observe(fixture->operation, &observed) == PG_OK && observed == PG_OK);
    CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
    CHECK(fixture->payload_destroys == 2);

    CHECK(pg_async_execution_end(invocation->execution) == PG_OK);
    CHECK(pg_async_execution_end(invocation->execution) == PG_OK);
    CHECK(pg_async_execution_release(invocation->execution) == PG_OK);
    CHECK(fixture->argument_destroys == 0 && fixture->provider_destroys == 0);
    return PG_OK;
}

static pg_status PG_CALL reject_entry(const pg_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;
    return PG_SCHEDULER_REJECTED;
}

static pg_status PG_CALL end_without_completion(const pg_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;
    CHECK(pg_async_execution_end(invocation->execution) == PG_OK);
    CHECK(pg_async_execution_release(invocation->execution) == PG_OK);
    CHECK(pg_async_completion_release(invocation->completion) == PG_OK);
    return PG_OK;
}

static pg_token bind(pg_token context, struct fixture* fixture) {
    const pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, {{11}}, &table, fixture, destroy_provider};
    pg_token provider = {0};
    CHECK(pg_provider_create(context, &descriptor, &provider) == PG_OK);
    return provider;
}

static void check_inline(void) {
    struct fixture fixture = {0};
    pg_token context = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    const pg_token provider = bind(context, &fixture);
    pg_async_payload args = {&fixture, destroy_arguments};
    pg_token prepared = {0};

    const pg_contract_id other = {{12}};
    CHECK(pg_async_prepare(context, provider, other, sizeof(table), contract, inline_entry, &args, &prepared) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(args.data == &fixture && prepared.ticket == 0);
    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, inline_entry, &args, &prepared) == PG_OK);
    CHECK(args.data == NULL && args.destroy == NULL);
    CHECK(pg_provider_release(provider) == PG_OK);
    CHECK(fixture.provider_destroys == 0 && fixture.argument_destroys == 0);

    CHECK(pg_async_start(prepared, &fixture.operation) == PG_OK);
    CHECK(fixture.operation.ticket != 0 && fixture.entries == 1);
    CHECK(fixture.argument_destroys == 1 && fixture.provider_destroys == 1);
    pg_token duplicate = {0};
    CHECK(pg_async_start(prepared, &duplicate) == PG_INVALID_STATE && duplicate.ticket == 0);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_async_operation_release(fixture.operation) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

static void check_failures(void) {
    struct fixture fixture = {0};
    pg_token context = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    const pg_token provider = bind(context, &fixture);
    const pg_async_entry entries[] = {reject_entry, end_without_completion};
    const pg_status outcomes[] = {PG_SCHEDULER_REJECTED, PG_PROVIDER_FAILED};

    for (unsigned index = 0; index < sizeof(entries) / sizeof(*entries); ++index) {
        pg_async_payload args = {&fixture, destroy_arguments};
        pg_token prepared = {0};
        pg_token owner = {0};
        CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, entries[index], &args, &prepared) == PG_OK);
        CHECK(pg_async_start(prepared, &owner) == PG_OK);
        CHECK(pg_async_prepared_release(prepared) == PG_OK);

        pg_async_delivery delivery = {0};
        CHECK(pg_async_delivery_claim(owner, contract, &delivery) == PG_OK && delivery.status == outcomes[index] && delivery.data == NULL);
        CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_OK);
        CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
        pg_status actual = 0;
        CHECK(pg_async_observe(owner, &actual) == PG_OK && actual == outcomes[index]);
        CHECK(pg_async_operation_release(owner) == PG_OK);
    }

    pg_async_payload args = {&fixture, destroy_arguments};
    pg_token unstarted = {0};
    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, reject_entry, &args, &unstarted) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(fixture.argument_destroys == 3 && fixture.provider_destroys == 1 && fixture.entries == 2);
    pg_token revoked = {0};
    CHECK(pg_async_start(unstarted, &revoked) == PG_CLOSED_CONTEXT && revoked.ticket == 0);
    CHECK(pg_async_start(unstarted, &revoked) == PG_INVALID_STATE);
    CHECK(pg_async_prepared_release(unstarted) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

int main(void) {
    check_inline();
    check_failures();
    return 0;
}
