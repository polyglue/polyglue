#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "agents.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token agent = POLYGLUE_TOKEN_INIT;
static int agentsDestroyed = 0;

static polyglue_status POLYGLUE_CALL name(void* cookie, agents_agent_name_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_bytes_view text = {(const uint8_t*)"Ada", 3};
    (void)cookie;
    return submit(resultCookie, text);
}

static void finish(polyglue_token completion, polyglue_token execution) {
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK && polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL hire(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view requested) {
    (void)cookie;
    (void)requested;
    CHECK(agents_broker_hire_complete(completion, agent) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

/* The argument is retained by the async start, so the provider can call it even after the caller released its owner. */
static polyglue_status POLYGLUE_CALL introduce(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token introduced, polyglue_bytes_view greeting) {
    polyglue_token text = POLYGLUE_TOKEN_INIT;
    (void)cookie;
    (void)greeting;
    CHECK(agents_agent_name(introduced, &text, NULL) == POLYGLUE_OK);
    CHECK(agents_broker_introduce_complete(completion, greeting) == POLYGLUE_OK);
    polyglue_value_clear(&text);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_agent(void* cookie) {
    (void)cookie;
    ++agentsDestroyed;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    static const agents_agent_table agentTable = {{POLYGLUE_ABI_VERSION, sizeof(agents_agent_table)}, name};
    static const agents_broker_table brokerTable = {{POLYGLUE_ABI_VERSION, sizeof(agents_broker_table)}, hire, introduce};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token broker = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token hired = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(agents_agent_bind(context, &agentTable, NULL, destroy_agent, &agent) == POLYGLUE_OK);
    CHECK(agents_broker_bind(context, &brokerTable, NULL, destroy, &broker) == POLYGLUE_OK);

    const polyglue_bytes_view ada = {(const uint8_t*)"Ada", 3};
    CHECK(agents_broker_hire(context, broker, ada, &operation) == POLYGLUE_OK);
    CHECK(agents_broker_hire_take(operation, &hired, NULL) == POLYGLUE_OK && !polyglue_provider_is_empty(hired));
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    polyglue_provider_clear(&hired);
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    operation = empty;

    polyglue_token greeting = POLYGLUE_TOKEN_INIT;
    const polyglue_bytes_view hello = {(const uint8_t*)"Hello", 5};
    CHECK(agents_broker_introduce(context, broker, agent, hello, &operation) == POLYGLUE_OK);
    CHECK(agents_broker_introduce_take(operation, &greeting, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&greeting);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    operation = empty;

    CHECK(agents_broker_introduce(context, broker, empty, hello, &operation) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(agent) == POLYGLUE_OK && agentsDestroyed == 1);
    CHECK(polyglue_provider_release(broker) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C async references passed");
    return 0;
}
