#include <polyglue/async.h>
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

struct fixture {
    polyglue_token operation;
    unsigned entries;
    unsigned argumentDestroys;
    unsigned payloadDestroys;
    unsigned providerDestroys;
};

static const polyglue_abi_header table = {POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
static const polyglue_contract_id contract = {{11}};

static void POLYGLUE_CALL destroy_arguments(void* data) {
    ++((struct fixture*)data)->argumentDestroys;
}

static void POLYGLUE_CALL destroy_result(void* data) {
    ++((struct fixture*)data)->payloadDestroys;
}

static void POLYGLUE_CALL destroy_provider(void* data) {
    ++((struct fixture*)data)->providerDestroys;
}

static polyglue_status POLYGLUE_CALL inline_entry(const polyglue_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;

    CHECK(invocation->table == &table);
    CHECK(invocation->arguments == fixture);
    CHECK(fixture->operation.ticket != 0);
    CHECK(fixture->argumentDestroys == 0);
    CHECK(polyglue_async_execution_release(invocation->execution, NULL) == POLYGLUE_INVALID_STATE);

    polyglue_status observed = 90;
    CHECK(polyglue_async_observe(fixture->operation, &observed, NULL) == POLYGLUE_NOT_READY && observed == 0);

    polyglue_async_payload payload = {fixture, destroy_result, sizeof(*fixture)};
    CHECK(polyglue_async_complete(fixture->operation, contract, POLYGLUE_OK, &payload, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(payload.data == fixture && fixture->payloadDestroys == 0);

    polyglue_async_payload invalid = {fixture, NULL, sizeof(*fixture)};
    CHECK(polyglue_async_complete(invocation->completion, contract, POLYGLUE_OK, &invalid, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(invalid.data == fixture);

    CHECK(polyglue_async_complete(invocation->completion, contract, POLYGLUE_OK, &payload, NULL) == POLYGLUE_OK);
    CHECK(payload.data == NULL && payload.destroy == NULL);
    CHECK(polyglue_async_observe(fixture->operation, &observed, NULL) == POLYGLUE_NOT_READY);

    polyglue_token retained = {{0}, 0, 0};
    CHECK(polyglue_async_completion_retain(invocation->completion, &retained, NULL) == POLYGLUE_OK);
    CHECK(retained.ticket != invocation->completion.ticket);
    CHECK(polyglue_async_completion_release(invocation->completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(invocation->completion, NULL) == POLYGLUE_STALE_HANDLE);

    polyglue_async_payload duplicate = {fixture, destroy_result, sizeof(*fixture)};
    CHECK(polyglue_async_complete(retained, contract, POLYGLUE_OK, &duplicate, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(duplicate.data == NULL && fixture->payloadDestroys == 1);
    CHECK(polyglue_async_completion_release(retained, NULL) == POLYGLUE_OK);

    polyglue_async_delivery delivery = {0};
    CHECK(polyglue_async_delivery_claim(fixture->operation, contract, &delivery, NULL) == POLYGLUE_OK);
    CHECK(delivery.status == POLYGLUE_OK && delivery.data == fixture);
    CHECK(polyglue_async_delivery_claim(fixture->operation, contract, &delivery, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_cancel(fixture->operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_observe(fixture->operation, &observed, NULL) == POLYGLUE_OK && observed == POLYGLUE_OK);
    CHECK(polyglue_async_delivery_release(delivery.owner, NULL) == POLYGLUE_OK);
    CHECK(fixture->payloadDestroys == 2);

    CHECK(polyglue_async_execution_end(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(fixture->argumentDestroys == 0 && fixture->providerDestroys == 0);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reject_entry(const polyglue_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;
    return POLYGLUE_SCHEDULER_REJECTED;
}

static polyglue_status POLYGLUE_CALL end_without_completion(const polyglue_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    ++fixture->entries;
    CHECK(polyglue_async_execution_end(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(invocation->completion, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

/* The caller owns the published output, so it may take the operation and clear the output while the start still runs. */
static polyglue_status POLYGLUE_CALL take_output(const polyglue_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    const polyglue_token operation = fixture->operation;
    fixture->operation = (polyglue_token)POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    return end_without_completion(invocation);
}

static polyglue_error_details* details_of(polyglue_status code, const char* message) {
    polyglue_error_details* details = NULL;
    CHECK(polyglue_error_details_create(code, polyglue_error_text("demo.Store.load"), polyglue_error_text("provider"), polyglue_error_text(message), &details) == POLYGLUE_OK);
    return details;
}

/* polyglue_async_fail takes the details on every path, so the sanitizer run proves a rejected call leaks nothing. */
static polyglue_status POLYGLUE_CALL fail_with_details(const polyglue_async_invocation* invocation) {
    struct fixture* fixture = invocation->cookie;
    const polyglue_contract_id other = {{12}};
    ++fixture->entries;
    CHECK(polyglue_async_fail(invocation->completion, contract, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_fail(invocation->completion, contract, details_of(POLYGLUE_NOT_READY, "not a terminal status"), NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_fail(invocation->completion, other, details_of(POLYGLUE_PROVIDER_FAILED, "wrong contract"), NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(polyglue_async_fail(invocation->completion, contract, details_of(POLYGLUE_PROVIDER_FAILED, "offline"), NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_fail(invocation->completion, contract, details_of(POLYGLUE_PROVIDER_FAILED, "twice"), NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_execution_end(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(invocation->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(invocation->completion, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static polyglue_token bind(polyglue_token context, struct fixture* fixture) {
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{11}}, &table, fixture, destroy_provider};
    polyglue_token provider = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_provider_create(context, &descriptor, &provider, NULL) == POLYGLUE_OK);
    return provider;
}

static void check_inline(void) {
    struct fixture fixture = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    const polyglue_token provider = bind(context, &fixture);
    polyglue_async_payload args = {&fixture, destroy_arguments, sizeof(fixture)};
    polyglue_token prepared = POLYGLUE_TOKEN_INIT;

    const polyglue_contract_id other = {{12}};
    CHECK(polyglue_async_prepare(context, provider, other, sizeof(table), contract, inline_entry, &args, &prepared, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(args.data == &fixture && prepared.ticket == 0);
    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, inline_entry, &args, &prepared, NULL) == POLYGLUE_OK);
    CHECK(args.data == NULL && args.destroy == NULL);
    CHECK(polyglue_provider_release(provider, NULL) == POLYGLUE_OK);
    CHECK(fixture.providerDestroys == 0 && fixture.argumentDestroys == 0);

    CHECK(polyglue_async_start(prepared, &fixture.operation, NULL) == POLYGLUE_OK);
    CHECK(fixture.operation.ticket != 0 && fixture.entries == 1);
    CHECK(fixture.argumentDestroys == 1 && fixture.providerDestroys == 1);
    polyglue_token duplicate = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_start(prepared, &duplicate, NULL) == POLYGLUE_INVALID_STATE && duplicate.ticket == 0);
    CHECK(polyglue_async_prepared_release(prepared, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_async_operation_release(fixture.operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

static void check_failures(void) {
    struct fixture fixture = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    const polyglue_token provider = bind(context, &fixture);
    const polyglue_async_entry entries[] = {reject_entry, end_without_completion, fail_with_details};
    const polyglue_status outcomes[] = {POLYGLUE_SCHEDULER_REJECTED, POLYGLUE_PROVIDER_FAILED, POLYGLUE_PROVIDER_FAILED};

    for (unsigned index = 0; index < sizeof(entries) / sizeof(*entries); ++index) {
        polyglue_async_payload args = {&fixture, destroy_arguments, sizeof(fixture)};
        polyglue_token prepared = POLYGLUE_TOKEN_INIT;
        polyglue_token owner = POLYGLUE_TOKEN_INIT;
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, entries[index], &args, &prepared, NULL) == POLYGLUE_OK);
        CHECK(polyglue_async_start(prepared, &owner, NULL) == POLYGLUE_OK);
        CHECK(polyglue_async_prepared_release(prepared, NULL) == POLYGLUE_OK);

        polyglue_async_delivery delivery = {0};
        CHECK(polyglue_async_delivery_claim(owner, contract, &delivery, NULL) == POLYGLUE_OK && delivery.status == outcomes[index]);

        /* Only a provider that failed with details leaves them as the delivery's data. */
        if (entries[index] == fail_with_details) {
            const polyglue_error_details* details = delivery.data;
            const polyglue_bytes_view message = polyglue_error_details_message(details);
            CHECK(details != NULL && polyglue_error_details_code(details) == POLYGLUE_PROVIDER_FAILED);
            CHECK(message.size == 7 && memcmp(message.data, "offline", 7) == 0);
        } else {
            CHECK(delivery.data == NULL);
        }

        CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK, NULL) == POLYGLUE_OK);
        CHECK(polyglue_async_delivery_release(delivery.owner, NULL) == POLYGLUE_OK);
        polyglue_status actual = 0;
        CHECK(polyglue_async_observe(owner, &actual, NULL) == POLYGLUE_OK && actual == outcomes[index]);
        CHECK(polyglue_async_operation_release(owner, NULL) == POLYGLUE_OK);
    }

    polyglue_async_payload args = {&fixture, destroy_arguments, sizeof(fixture)};
    polyglue_token unstarted = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, reject_entry, &args, &unstarted, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(provider, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(fixture.argumentDestroys == 4 && fixture.providerDestroys == 1 && fixture.entries == 3);
    polyglue_token revoked = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_start(unstarted, &revoked, NULL) == POLYGLUE_CLOSED_CONTEXT && revoked.ticket == 0);
    CHECK(polyglue_async_start(unstarted, &revoked, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_prepared_release(unstarted, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

static void check_taken_output(void) {
    struct fixture fixture = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    const polyglue_token provider = bind(context, &fixture);
    polyglue_async_payload args = {&fixture, destroy_arguments, sizeof(fixture)};
    polyglue_token prepared = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, take_output, &args, &prepared, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_start(prepared, &fixture.operation, NULL) == POLYGLUE_OK);
    CHECK(fixture.entries == 1 && fixture.operation.ticket == 0);
    CHECK(polyglue_async_prepared_release(prepared, NULL) == POLYGLUE_OK && polyglue_provider_release(provider, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

int main(void) {
    check_taken_output();
    check_inline();
    check_failures();
    return 0;
}
