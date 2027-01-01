#include <async-example/switch-reading.h>
#include <async-example/toggle.h>
#include <math.h>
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

static polyglue_status accepts(void* cookie, int32_t count, uint8_t enabled, polyglue_reply* reply, polyglue_error_details** details) {
    unsigned* calls = cookie;
    ++*calls;
    const uint8_t value = count < 0 ? 2 : enabled;
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status inspect(void* cookie, async_example_switch_reading input, polyglue_reply* reply, polyglue_error_details** details) {
    unsigned* calls = cookie;
    ++*calls;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status apply(void* cookie, uint8_t enabled, polyglue_completion completion, polyglue_error_details** details) {
    unsigned* calls = cookie;
    ++*calls;
    const uint8_t value = enabled ? 2 : 0;
    CHECK(polyglue_async_complete(completion, &value, sizeof(value), NULL) == (enabled ? POLYGLUE_INVALID_DESCRIPTOR : POLYGLUE_OK));
    return polyglue_async_end(completion, details);
}

static polyglue_status widen(void* cookie, float value, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    const double wide = value;
    CHECK(polyglue_async_complete(completion, &wide, sizeof(wide), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

int main(void) {
    static const async_example_toggle_table table = {accepts, inspect, apply, widen};
    unsigned calls = 0;
    polyglue_token toggle = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_toggle_implement(&table, &calls, NULL, NULL, &toggle, NULL) == POLYGLUE_OK);

    uint8_t value = 0;
    CHECK(async_example_toggle_accepts(toggle, 80, 1, &value, NULL) == POLYGLUE_OK && value == 1);
    CHECK(async_example_toggle_accepts(toggle, 80, 2, &value, NULL) == POLYGLUE_INVALID_ARGUMENT && calls == 1);
    CHECK(async_example_toggle_accepts(toggle, -1, 1, &value, NULL) == POLYGLUE_INVALID_DESCRIPTOR && value == 1);
    async_example_switch_reading reading = {{0}};
    const async_example_switch_reading valid = {{1, 255}};
    const async_example_switch_reading invalid = {{255, 1}};
    CHECK(async_example_toggle_inspect(toggle, valid, &reading, NULL) == POLYGLUE_OK && reading.state.enabled == 1 && reading.state.level == 255);
    CHECK(async_example_toggle_inspect(toggle, invalid, &reading, NULL) == POLYGLUE_INVALID_ARGUMENT && calls == 3);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_toggle_apply(toggle, 255, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT && operation.ticket == 0 && calls == 3);
    CHECK(async_example_toggle_apply(toggle, 1, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &value, sizeof(value), NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_toggle_apply(toggle, 0, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &value, sizeof(value), NULL, NULL) == POLYGLUE_OK && value == 0);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    double wide = 1.0;
    CHECK(async_example_toggle_widen(toggle, -0.0f, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &wide, sizeof(wide), NULL, NULL) == POLYGLUE_OK && wide == 0.0 && signbit(wide));
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(toggle, NULL) == POLYGLUE_OK);
    return 0;
}
