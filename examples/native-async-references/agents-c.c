#include "polyglue-native.h"

#include <polyglue/value.h>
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

static pg_token agent = {{0, 0}, 0, 0};
static int agents_destroyed = 0;

static pg_status PG_CALL name(void *cookie, polyglue_submit_pg_agents_call_agent_name submit, void *result_cookie) {
    const pg_bytes_view text = {(const uint8_t *)"Ada", 3};
    (void)cookie;
    return submit(result_cookie, text);
}

static void finish(pg_token completion, pg_token execution) {
    CHECK(pg_async_execution_end(execution) == PG_OK && pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
}

static pg_status PG_CALL hire(void *cookie, pg_token completion, pg_token execution, pg_bytes_view requested) {
    (void)cookie;
    (void)requested;
    CHECK(pg_agents_async_broker_hire_complete(completion, agent) == PG_OK);
    finish(completion, execution);
    return PG_OK;
}

/* The argument is retained by the async start, so the provider can call it even after the caller released its owner. */
static pg_status PG_CALL introduce(void *cookie, pg_token completion, pg_token execution, pg_token introduced, pg_bytes_view greeting) {
    pg_token text = {{0, 0}, 0, 0};
    (void)cookie;
    (void)greeting;
    CHECK(pg_agents_call_agent_name(introduced, &text) == PG_OK);
    CHECK(pg_agents_async_broker_introduce_complete(completion, greeting) == PG_OK);
    pg_value_clear(&text);
    finish(completion, execution);
    return PG_OK;
}

static void PG_CALL destroy_agent(void *cookie) {
    (void)cookie;
    ++agents_destroyed;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const pg_agents_interface_agent_table agent_table = {{PG_ABI_VERSION, sizeof(pg_agents_interface_agent_table)}, name};
    static const pg_agents_interface_broker_table broker_table = {{PG_ABI_VERSION, sizeof(pg_agents_interface_broker_table)}, hire, introduce};
    pg_token context = {{0, 0}, 0, 0};
    pg_token broker = {{0, 0}, 0, 0};
    pg_token operation = {{0, 0}, 0, 0};
    pg_token hired = {{0, 0}, 0, 0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_agents_interface_agent_bind(context, &agent_table, NULL, destroy_agent, &agent) == PG_OK);
    CHECK(pg_agents_interface_broker_bind(context, &broker_table, NULL, destroy, &broker) == PG_OK);

    const pg_bytes_view ada = {(const uint8_t *)"Ada", 3};
    CHECK(pg_agents_call_broker_hire(context, broker, ada, &operation) == PG_OK);
    CHECK(pg_agents_async_broker_hire_take(operation, &hired) == PG_OK && !pg_provider_is_empty(hired));
    CHECK(pg_async_operation_release(operation) == PG_OK);
    pg_provider_clear(&hired);
    const pg_token empty = {{0, 0}, 0, 0};
    operation = empty;

    pg_token greeting = {{0, 0}, 0, 0};
    const pg_bytes_view hello = {(const uint8_t *)"Hello", 5};
    CHECK(pg_agents_call_broker_introduce(context, broker, agent, hello, &operation) == PG_OK);
    CHECK(pg_agents_async_broker_introduce_take(operation, &greeting) == PG_OK);
    pg_value_clear(&greeting);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    operation = empty;

    CHECK(pg_agents_call_broker_introduce(context, broker, empty, hello, &operation) == PG_INVALID_ARGUMENT);

    CHECK(pg_provider_release(agent) == PG_OK && agents_destroyed == 1);
    CHECK(pg_provider_release(broker) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C async references passed");
    return 0;
}
