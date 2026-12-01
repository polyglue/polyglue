#include <stdio.h>
#include <stdlib.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct Sensor {
    polyglue_token completion;
    polyglue_token execution;
    polyglue_async_example_value_reading reading;
    int pending;
} Sensor;

typedef struct Outcome {
    unsigned calls;
    polyglue_status status;
    polyglue_async_example_value_reading reading;
} Outcome;

static polyglue_status POLYGLUE_CALL calibrate(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_async_example_value_reading input, int16_t offset) {
    Sensor* sensor = cookie;
    sensor->completion = completion;
    sensor->execution = execution;
    sensor->reading = (polyglue_async_example_value_reading){input.sensor, input.value - offset};
    sensor->pending = 1;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    CHECK(polyglue_async_example_async_sensor_reset_fail(completion, POLYGLUE_PROVIDER_FAILED) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, uint32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 0;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_sensor(void* cookie) {
    (void)cookie;
}

static void POLYGLUE_CALL calibrated(void* user, polyglue_status status, polyglue_async_example_value_reading* result) {
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->reading = *result;
    }
}

static void POLYGLUE_CALL reset_done(void* user, polyglue_status status) {
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;
}

static void finish(Sensor* sensor) {
    CHECK(polyglue_async_example_async_sensor_calibrate_complete(sensor->completion, sensor->reading) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(sensor->execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(sensor->execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(sensor->completion) == POLYGLUE_OK);
    sensor->pending = 0;
}

int main(void) {
    static const polyglue_async_example_interface_sensor_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_async_example_interface_sensor_table)}, calibrate, reset, count};
    Sensor sensor = {0};
    Outcome delayed = {0};
    Outcome failed = {0};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_async_example_interface_sensor_bind(context, &table, &sensor, destroy_sensor, &owner) == POLYGLUE_OK);

    const polyglue_async_example_value_reading input = {7, 40};
    CHECK(polyglue_async_example_async_sensor_calibrate_start_completion(context, owner, input, 2, NULL, &delayed) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_example_async_sensor_calibrate_start_completion(context, owner, input, 2, calibrated, &delayed) == POLYGLUE_OK);
    CHECK(sensor.pending && delayed.calls == 0);
    finish(&sensor);
    CHECK(delayed.calls == 1 && delayed.status == POLYGLUE_OK && delayed.reading.sensor == 7 && delayed.reading.value == 38);

    CHECK(polyglue_async_example_async_sensor_reset_start_completion(context, owner, reset_done, &failed) == POLYGLUE_OK);
    CHECK(failed.calls == 1 && failed.status == POLYGLUE_PROVIDER_FAILED);

    Outcome closing = {0};
    CHECK(polyglue_async_example_async_sensor_calibrate_start_completion(context, owner, input, 1, calibrated, &closing) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(closing.calls == 1 && closing.status == POLYGLUE_CANCELLED);
    CHECK(polyglue_async_example_async_sensor_calibrate_complete(sensor.completion, sensor.reading) != POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(sensor.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(sensor.execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(sensor.completion) == POLYGLUE_OK);
    CHECK(closing.calls == 1);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("Completion functions passed");
    return 0;
}
