#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token agent = {{0, 0}, 0, 0};
static int agentsDestroyed = 0;

static polyglue_status POLYGLUE_CALL name(void* cookie, polyglue_submit_polyglue_agents_call_agent_name submit, void* resultCookie, polyglue_error_details** details) {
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
    CHECK(polyglue_agents_async_broker_hire_complete(completion, agent) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

/* The argument is retained by the async start, so the provider can call it even after the caller released its owner. */
static polyglue_status POLYGLUE_CALL introduce(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token introduced, polyglue_bytes_view greeting) {
    polyglue_token text = {{0, 0}, 0, 0};
    (void)cookie;
    (void)greeting;
    CHECK(polyglue_agents_call_agent_name(introduced, &text, NULL) == POLYGLUE_OK);
    CHECK(polyglue_agents_async_broker_introduce_complete(completion, greeting) == POLYGLUE_OK);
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
    static const polyglue_agents_interface_agent_table agentTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_agents_interface_agent_table)}, name};
    static const polyglue_agents_interface_broker_table brokerTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_agents_interface_broker_table)}, hire, introduce};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token broker = {{0, 0}, 0, 0};
    polyglue_token operation = {{0, 0}, 0, 0};
    polyglue_token hired = {{0, 0}, 0, 0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_agents_interface_agent_bind(context, &agentTable, NULL, destroy_agent, &agent) == POLYGLUE_OK);
    CHECK(polyglue_agents_interface_broker_bind(context, &brokerTable, NULL, destroy, &broker) == POLYGLUE_OK);

    const polyglue_bytes_view ada = {(const uint8_t*)"Ada", 3};
    CHECK(polyglue_agents_call_broker_hire(context, broker, ada, &operation) == POLYGLUE_OK);
    CHECK(polyglue_agents_async_broker_hire_take(operation, &hired) == POLYGLUE_OK && !polyglue_provider_is_empty(hired));
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    polyglue_provider_clear(&hired);
    const polyglue_token empty = {{0, 0}, 0, 0};
    operation = empty;

    polyglue_token greeting = {{0, 0}, 0, 0};
    const polyglue_bytes_view hello = {(const uint8_t*)"Hello", 5};
    CHECK(polyglue_agents_call_broker_introduce(context, broker, agent, hello, &operation) == POLYGLUE_OK);
    CHECK(polyglue_agents_async_broker_introduce_take(operation, &greeting) == POLYGLUE_OK);
    polyglue_value_clear(&greeting);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    operation = empty;

    CHECK(polyglue_agents_call_broker_introduce(context, broker, empty, hello, &operation) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(agent) == POLYGLUE_OK && agentsDestroyed == 1);
    CHECK(polyglue_provider_release(broker) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C async references passed");
    return 0;
}
