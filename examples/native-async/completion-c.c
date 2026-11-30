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
    pg_token completion;
    pg_token execution;
    pg_async_example_value_reading reading;
    int pending;
} Sensor;

typedef struct Outcome {
    unsigned calls;
    pg_status status;
    pg_async_example_value_reading reading;
} Outcome;

static pg_status PG_CALL calibrate(void* cookie, pg_token completion, pg_token execution, pg_async_example_value_reading input, int16_t offset) {
    Sensor* sensor = cookie;
    sensor->completion = completion;
    sensor->execution = execution;
    sensor->reading = (pg_async_example_value_reading){input.sensor, input.value - offset};
    sensor->pending = 1;
    return PG_OK;
}

static pg_status PG_CALL reset(void* cookie, pg_token completion, pg_token execution) {
    (void)cookie;
    CHECK(pg_async_example_async_sensor_reset_fail(completion, PG_PROVIDER_FAILED) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static pg_status PG_CALL count(void* cookie, uint32_t* result) {
    (void)cookie;
    *result = 0;
    return PG_OK;
}

static void PG_CALL destroy_sensor(void* cookie) {
    (void)cookie;
}

static void PG_CALL calibrated(void* user, pg_status status, pg_async_example_value_reading* result) {
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->reading = *result;
    }
}

static void PG_CALL reset_done(void* user, pg_status status) {
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;
}

static void finish(Sensor* sensor) {
    CHECK(pg_async_example_async_sensor_calibrate_complete(sensor->completion, sensor->reading) == PG_OK);
    CHECK(pg_async_execution_end(sensor->execution) == PG_OK);
    CHECK(pg_async_execution_release(sensor->execution) == PG_OK);
    CHECK(pg_async_completion_release(sensor->completion) == PG_OK);
    sensor->pending = 0;
}

int main(void) {
    static const pg_async_example_interface_sensor_table table = {{PG_ABI_VERSION, sizeof(pg_async_example_interface_sensor_table)}, calibrate, reset, count};
    Sensor sensor = {0};
    Outcome delayed = {0};
    Outcome failed = {0};
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_async_example_interface_sensor_bind(context, &table, &sensor, destroy_sensor, &owner) == PG_OK);

    const pg_async_example_value_reading input = {7, 40};
    CHECK(pg_async_example_async_sensor_calibrate_start_completion(context, owner, input, 2, NULL, &delayed) == PG_INVALID_ARGUMENT);
    CHECK(pg_async_example_async_sensor_calibrate_start_completion(context, owner, input, 2, calibrated, &delayed) == PG_OK);
    CHECK(sensor.pending && delayed.calls == 0);
    finish(&sensor);
    CHECK(delayed.calls == 1 && delayed.status == PG_OK && delayed.reading.sensor == 7 && delayed.reading.value == 38);

    CHECK(pg_async_example_async_sensor_reset_start_completion(context, owner, reset_done, &failed) == PG_OK);
    CHECK(failed.calls == 1 && failed.status == PG_PROVIDER_FAILED);

    Outcome closing = {0};
    CHECK(pg_async_example_async_sensor_calibrate_start_completion(context, owner, input, 1, calibrated, &closing) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(closing.calls == 1 && closing.status == PG_CANCELLED);
    CHECK(pg_async_example_async_sensor_calibrate_complete(sensor.completion, sensor.reading) != PG_OK);
    CHECK(pg_async_execution_end(sensor.execution) == PG_OK);
    CHECK(pg_async_execution_release(sensor.execution) == PG_OK);
    CHECK(pg_async_completion_release(sensor.completion) == PG_OK);
    CHECK(closing.calls == 1);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    puts("Completion functions passed");
    return 0;
}
