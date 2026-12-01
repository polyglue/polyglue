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
    uint8_t rawResult;
} Fixture;

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL accepts(void* cookie, int32_t count, uint8_t enabled, uint8_t* output, polyglue_error_details** details) {
    (void)details;

    Fixture* fixture = cookie;
    ++fixture->calls;
    *output = count < 0 ? 2 : enabled;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL inspect(void* cookie, polyglue_async_example_value_switch_reading input, polyglue_async_example_value_switch_reading* output, polyglue_error_details** details) {
    (void)details;

    Fixture* fixture = cookie;
    ++fixture->calls;
    *output = input;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL apply(void* cookie, polyglue_token completion, polyglue_token execution, uint8_t enabled) {
    Fixture* fixture = cookie;
    ++fixture->calls;

    if (fixture->rawResult) {
        polyglue_async_payload payload = {&fixture->rawResult, destroy};
        CHECK(polyglue_async_complete(completion, polyglue_async_example_async_toggle_apply_contract(), POLYGLUE_OK, &payload) == POLYGLUE_OK);
    } else if (enabled) {
        CHECK(polyglue_async_example_async_toggle_apply_complete(completion, 2) == POLYGLUE_INVALID_DESCRIPTOR);
    } else {
        CHECK(polyglue_async_example_async_toggle_apply_complete(completion, 0) == POLYGLUE_OK);
    }

    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL widen(void* cookie, polyglue_token completion, polyglue_token execution, float value) {
    (void)cookie;
    CHECK(polyglue_async_example_async_toggle_widen_complete(completion, value) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

int main(void) {
    const polyglue_async_example_interface_toggle_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, accepts, inspect, apply, widen};
    Fixture fixture = {0};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_async_example_interface_toggle_bind(context, &table, &fixture, destroy, &owner) == POLYGLUE_OK);

    uint8_t value = 0;
    CHECK(polyglue_async_example_call_toggle_accepts(owner, 80, 1, &value, NULL) == POLYGLUE_OK && value == 1);
    CHECK(polyglue_async_example_call_toggle_accepts(owner, 80, 2, &value, NULL) == POLYGLUE_INVALID_ARGUMENT && fixture.calls == 1);
    CHECK(polyglue_async_example_call_toggle_accepts(owner, -1, 1, &value, NULL) == POLYGLUE_INVALID_DESCRIPTOR && value == 0);
    polyglue_async_example_value_switch_reading reading = {{0}};
    const polyglue_async_example_value_switch_reading valid = {{1, 255}};
    const polyglue_async_example_value_switch_reading invalid = {{255, 1}};
    CHECK(polyglue_async_example_call_toggle_inspect(owner, valid, &reading, NULL) == POLYGLUE_OK && reading.state.enabled == 1 && reading.state.level == 255);
    CHECK(polyglue_async_example_call_toggle_inspect(owner, invalid, &reading, NULL) == POLYGLUE_INVALID_ARGUMENT && fixture.calls == 3);

    polyglue_token operation = {0};
    CHECK(polyglue_async_example_call_toggle_apply(context, owner, 255, &operation) == POLYGLUE_INVALID_ARGUMENT && operation.ticket == 0 && fixture.calls == 3);
    CHECK(polyglue_async_example_call_toggle_apply(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_toggle_apply_take(operation, &value) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    fixture.rawResult = 255;
    CHECK(polyglue_async_example_call_toggle_apply(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_toggle_apply_take(operation, &value) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    fixture.rawResult = 0;
    CHECK(polyglue_async_example_call_toggle_apply(context, owner, 0, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_toggle_apply_take(operation, &value) == POLYGLUE_OK && value == 0);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    operation = (polyglue_token){0};
    double wide = 1.0;
    CHECK(polyglue_async_example_call_toggle_widen(context, owner, -0.0f, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_example_async_toggle_widen_take(operation, &wide) == POLYGLUE_OK && wide == 0.0 && signbit(wide));
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    return 0;
}
