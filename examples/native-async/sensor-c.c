#include <polyglue/cancellation.h>
#include <stdio.h>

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
    uint32_t starts;
    uint32_t destroys;
} Sensor;

typedef struct Wakeup {
    unsigned signals;
    unsigned destroys;
} Wakeup;

static void PG_CALL signal_ready(void* data) {
    Wakeup* wakeup = data;
    wakeup->signals += 1;
}

static void PG_CALL destroy_wakeup(void* data) {
    Wakeup* wakeup = data;
    wakeup->destroys += 1;
}

static pg_status PG_CALL begin_calibration(void* cookie, pg_token completion, pg_token execution, pg_async_example_value_reading input, int16_t offset) {
    Sensor* sensor = cookie;
    sensor->starts += 1;

    if (offset < 0) {
        return PG_SCHEDULER_REJECTED;
    }

    sensor->completion = completion;
    sensor->execution = execution;
    sensor->reading = (pg_async_example_value_reading){input.sensor, input.value - offset};
    return PG_OK;
}

static pg_status PG_CALL reset(void* cookie, pg_token completion, pg_token execution) {
    Sensor* sensor = cookie;
    sensor->starts += 1;
    const pg_async_example_value_reading wrong_result = {0};
    CHECK(pg_async_example_async_sensor_calibrate_complete(completion, wrong_result) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(pg_async_example_async_sensor_reset_fail(completion, PG_OK) == PG_INVALID_ARGUMENT);
    CHECK(pg_async_example_async_sensor_reset_complete(completion) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static pg_status PG_CALL count(void* cookie, uint32_t* result) {
    Sensor* sensor = cookie;
    *result = sensor->starts;
    return PG_OK;
}

static void PG_CALL destroy_sensor(void* cookie) {
    Sensor* sensor = cookie;
    sensor->destroys += 1;
}

static void finish_calibration(const Sensor* sensor, pg_status expected) {
    CHECK(pg_async_example_async_sensor_reset_complete(sensor->completion) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(pg_async_example_async_sensor_calibrate_complete(sensor->completion, sensor->reading) == expected);
    CHECK(pg_async_execution_end(sensor->execution) == PG_OK);
    CHECK(pg_async_execution_release(sensor->execution) == PG_OK);
    CHECK(pg_async_completion_release(sensor->completion) == PG_OK);
}

int main(void) {
    const pg_async_example_interface_sensor_table table = {{PG_ABI_VERSION, sizeof(table)}, begin_calibration, reset, count};
    Sensor sensor = {0};
    pg_token context = {0};
    pg_token owner = {0};
    pg_token operation = {0};
    pg_async_example_value_reading result = {0};
    pg_async_example_value_reading reading = {UINT64_MAX - 2, 781};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_async_example_interface_sensor_bind(context, &table, &sensor, destroy_sensor, &owner) == PG_OK);

    CHECK(pg_async_example_call_sensor_calibrate(context, owner, reading, 58, &operation) == PG_OK);
    reading.value = 0;
    CHECK(pg_async_example_call_sensor_calibrate(context, owner, reading, 0, &operation) == PG_INVALID_ARGUMENT);
    CHECK(pg_async_example_async_sensor_reset_take(operation) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_NOT_READY);
    Wakeup deferred = {0};
    pg_notification notification = {&deferred, signal_ready, destroy_wakeup};
    CHECK(pg_async_watch(operation, &notification) == PG_OK && notification.data == NULL);
    CHECK(deferred.signals == 0 && deferred.destroys == 0);
    finish_calibration(&sensor, PG_OK);
    CHECK(deferred.signals == 1 && deferred.destroys == 1);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_OK);
    CHECK(result.sensor == UINT64_MAX - 2 && result.value == 723);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_INVALID_STATE);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_sensor_reset(context, owner, &operation) == PG_OK);
    Wakeup immediate = {0};
    notification = (pg_notification){&immediate, signal_ready, destroy_wakeup};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);
    CHECK(immediate.signals == 1 && immediate.destroys == 1);
    CHECK(pg_async_example_async_sensor_reset_take(operation) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_sensor_calibrate(context, owner, reading, 0, &operation) == PG_OK);
    CHECK(pg_async_example_async_sensor_calibrate_fail(sensor.completion, PG_PROVIDER_FAILED) == PG_OK);
    CHECK(pg_async_execution_end(sensor.execution) == PG_OK);
    CHECK(pg_async_execution_release(sensor.execution) == PG_OK);
    CHECK(pg_async_completion_release(sensor.completion) == PG_OK);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_PROVIDER_FAILED);
    CHECK(result.value == 723);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_sensor_calibrate(context, owner, reading, -1, &operation) == PG_OK);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_SCHEDULER_REJECTED);
    CHECK(result.value == 723);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    pg_token source = {0};
    pg_token token = {0};
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    CHECK(pg_async_example_async_sensor_calibrate_observing(context, owner, token, reading, 0, &operation) == PG_OK);
    Wakeup cancelled_wakeup = {0};
    notification = (pg_notification){&cancelled_wakeup, signal_ready, destroy_wakeup};
    CHECK(pg_async_watch(operation, &notification) == PG_OK);
    CHECK(pg_cancel_source_request(source) == PG_OK);
    CHECK(cancelled_wakeup.signals == 1 && cancelled_wakeup.destroys == 1);
    uint8_t cancelled = 0;
    CHECK(pg_async_execution_cancelled(sensor.execution, &cancelled) == PG_OK && cancelled);
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &result) == PG_CANCELLED);
    pg_token rejected = {0};
    CHECK(pg_async_example_async_sensor_reset_observing(context, owner, token, &rejected) == PG_CANCELLED && rejected.ticket == 0);
    uint32_t started = 0;
    CHECK(pg_async_example_call_sensor_count(owner, &started) == PG_OK && started == 5);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING && sensor.destroys == 0);
    finish_calibration(&sensor, PG_CANCELLED);
    CHECK(sensor.destroys == 1);
    CHECK(cancelled_wakeup.signals == 1 && cancelled_wakeup.destroys == 1);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    return 0;
}
