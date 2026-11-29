#include <math.h>
#include <stdio.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct Fixture {
    unsigned calls;
    uint8_t raw_result;
} Fixture;

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status PG_CALL accepts(void* cookie, int32_t count, uint8_t enabled, uint8_t* output) {
    Fixture* fixture = cookie;
    ++fixture->calls;
    *output = count < 0 ? 2 : enabled;
    return PG_OK;
}

static pg_status PG_CALL inspect(void* cookie, pg_async_example_value_switch_reading input, pg_async_example_value_switch_reading* output) {
    Fixture* fixture = cookie;
    ++fixture->calls;
    *output = input;
    return PG_OK;
}

static pg_status PG_CALL apply(void* cookie, pg_token completion, pg_token execution, uint8_t enabled) {
    Fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->raw_result) {
        pg_async_payload payload = {&fixture->raw_result, destroy};
        CHECK(pg_async_complete(completion, pg_async_example_async_toggle_apply_contract(), PG_OK, &payload) == PG_OK);
    } else if (enabled) {
        CHECK(pg_async_example_async_toggle_apply_complete(completion, 2) == PG_INVALID_DESCRIPTOR);
    } else {
        CHECK(pg_async_example_async_toggle_apply_complete(completion, 0) == PG_OK);
    }

    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static pg_status PG_CALL widen(void* cookie, pg_token completion, pg_token execution, float value) {
    (void)cookie;
    CHECK(pg_async_example_async_toggle_widen_complete(completion, value) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

int main(void) {
    const pg_async_example_interface_toggle_table table = {{PG_ABI_VERSION, sizeof(table)}, accepts, inspect, apply, widen};
    Fixture fixture = {0};
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_async_example_interface_toggle_bind(context, &table, &fixture, destroy, &owner) == PG_OK);

    uint8_t value = 0;
    CHECK(pg_async_example_call_toggle_accepts(owner, 80, 1, &value) == PG_OK && value == 1);
    CHECK(pg_async_example_call_toggle_accepts(owner, 80, 2, &value) == PG_INVALID_ARGUMENT && fixture.calls == 1);
    CHECK(pg_async_example_call_toggle_accepts(owner, -1, 1, &value) == PG_INVALID_DESCRIPTOR && value == 0);
    pg_async_example_value_switch_reading reading = {{0}};
    const pg_async_example_value_switch_reading valid = {{1, 255}};
    const pg_async_example_value_switch_reading invalid = {{255, 1}};
    CHECK(pg_async_example_call_toggle_inspect(owner, valid, &reading) == PG_OK && reading.state.enabled == 1 && reading.state.level == 255);
    CHECK(pg_async_example_call_toggle_inspect(owner, invalid, &reading) == PG_INVALID_ARGUMENT && fixture.calls == 3);

    pg_token operation = {0};
    CHECK(pg_async_example_call_toggle_apply(context, owner, 255, &operation) == PG_INVALID_ARGUMENT && operation.ticket == 0 && fixture.calls == 3);
    CHECK(pg_async_example_call_toggle_apply(context, owner, 1, &operation) == PG_OK);
    CHECK(pg_async_example_async_toggle_apply_take(operation, &value) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    fixture.raw_result = 255;
    CHECK(pg_async_example_call_toggle_apply(context, owner, 1, &operation) == PG_OK);
    CHECK(pg_async_example_async_toggle_apply_take(operation, &value) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    fixture.raw_result = 0;
    CHECK(pg_async_example_call_toggle_apply(context, owner, 0, &operation) == PG_OK);
    CHECK(pg_async_example_async_toggle_apply_take(operation, &value) == PG_OK && value == 0);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    operation = (pg_token){0};
    double wide = 1.0;
    CHECK(pg_async_example_call_toggle_widen(context, owner, -0.0f, &operation) == PG_OK);
    CHECK(pg_async_example_async_toggle_widen_take(operation, &wide) == PG_OK && wide == 0.0 && signbit(wide));
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    return 0;
}
