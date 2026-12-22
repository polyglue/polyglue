#include <polyglue/cancellation.h>
#include <stdio.h>
#include <string.h>

#include "async-example.h"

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
    async_example_reading reading;
    uint32_t starts;
    uint32_t destroys;
} Sensor;

typedef struct Wakeup {
    unsigned signals;
    unsigned destroys;
} Wakeup;

static void POLYGLUE_CALL signal_ready(void* data) {
    Wakeup* wakeup = data;
    wakeup->signals += 1;
}

static void POLYGLUE_CALL destroy_wakeup(void* data) {
    Wakeup* wakeup = data;
    wakeup->destroys += 1;
}

static polyglue_status POLYGLUE_CALL begin_calibration(void* cookie, polyglue_token completion, polyglue_token execution, async_example_reading input, int16_t offset) {
    Sensor* sensor = cookie;
    sensor->starts += 1;

    if (offset < 0) {
        return POLYGLUE_SCHEDULER_REJECTED;
    }

    sensor->completion = completion;
    sensor->execution = execution;
    sensor->reading = (async_example_reading){input.sensor, input.value - offset};
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_token completion, polyglue_token execution) {
    Sensor* sensor = cookie;
    sensor->starts += 1;
    const async_example_reading wrongResult = {0};
    CHECK(async_example_sensor_calibrate_complete(completion, wrongResult) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(async_example_sensor_reset_fail(completion, POLYGLUE_OK) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(async_example_sensor_reset_complete(completion) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, uint32_t* result, polyglue_error_details** details) {
    (void)details;

    Sensor* sensor = cookie;
    *result = sensor->starts;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_sensor(void* cookie) {
    Sensor* sensor = cookie;
    sensor->destroys += 1;
}

static void finish_calibration(const Sensor* sensor, polyglue_status expected) {
    CHECK(async_example_sensor_reset_complete(sensor->completion) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(async_example_sensor_calibrate_complete(sensor->completion, sensor->reading) == expected);
    CHECK(polyglue_async_execution_end(sensor->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(sensor->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(sensor->completion, NULL) == POLYGLUE_OK);
}

int main(void) {
    const async_example_sensor_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, begin_calibration, reset, count};
    Sensor sensor = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    async_example_reading result = {0};
    async_example_reading reading = {UINT64_MAX - 2, 781};
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(async_example_sensor_bind(context, &table, &sensor, destroy_sensor, &owner) == POLYGLUE_OK);

    CHECK(async_example_sensor_calibrate(context, owner, reading, 58, &operation) == POLYGLUE_OK);
    reading.value = 0;
    CHECK(async_example_sensor_calibrate(context, owner, reading, 0, &operation) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(async_example_sensor_reset_take(operation, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_NOT_READY);
    Wakeup deferred = {0};
    polyglue_notification notification = {&deferred, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK && notification.data == NULL);
    CHECK(deferred.signals == 0 && deferred.destroys == 0);
    finish_calibration(&sensor, POLYGLUE_OK);
    CHECK(deferred.signals == 1 && deferred.destroys == 1);
    CHECK(async_example_sensor_calibrate_take(operation, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_OK);
    CHECK(result.sensor == UINT64_MAX - 2 && result.value == 723);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_sensor_reset(context, owner, &operation) == POLYGLUE_OK);
    Wakeup immediate = {0};
    notification = (polyglue_notification){&immediate, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK);
    CHECK(immediate.signals == 1 && immediate.destroys == 1);
    CHECK(async_example_sensor_reset_take(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_sensor_calibrate(context, owner, reading, 0, &operation) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_fail(sensor.completion, POLYGLUE_PROVIDER_FAILED) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(sensor.execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(sensor.execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(sensor.completion, NULL) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_PROVIDER_FAILED);
    CHECK(result.value == 723);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    /* A provider that fails with error details gives the caller its operation, phase and message. */
    static const char operationName[] = "async_example.Sensor.calibrate";
    static const char phaseName[] = "provider";
    static const char reason[] = "The sensor is not calibrated";
    polyglue_error_details* published = NULL;
    polyglue_error_details* received = NULL;
    operation = (polyglue_token){0};
    CHECK(async_example_sensor_calibrate(context, owner, reading, 0, &operation) == POLYGLUE_OK);
    CHECK(polyglue_error_details_create(POLYGLUE_PROVIDER_FAILED, polyglue_error_text(operationName), polyglue_error_text(phaseName), polyglue_error_text(reason), &published) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_fail_details(sensor.completion, published) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(sensor.execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(sensor.execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(sensor.completion, NULL) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_take(operation, &result, &received) == POLYGLUE_PROVIDER_FAILED);
    CHECK(received != NULL && polyglue_error_details_code(received) == POLYGLUE_PROVIDER_FAILED);
    const polyglue_bytes_view message = polyglue_error_details_message(received);
    CHECK(message.size == sizeof(reason) - 1 && memcmp(message.data, reason, sizeof(reason) - 1) == 0);
    polyglue_error_details_destroy(received);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_sensor_calibrate(context, owner, reading, -1, &operation) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_SCHEDULER_REJECTED);
    CHECK(result.value == 723);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token token = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_cancel_source_create(context, &source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_token(source, &token, NULL) == POLYGLUE_OK);
    CHECK(async_example_sensor_calibrate_observing(context, owner, token, reading, 0, &operation) == POLYGLUE_OK);
    Wakeup cancelledWakeup = {0};
    notification = (polyglue_notification){&cancelledWakeup, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_request(source, NULL) == POLYGLUE_OK);
    CHECK(cancelledWakeup.signals == 1 && cancelledWakeup.destroys == 1);
    uint8_t cancelled = 0;
    CHECK(polyglue_async_execution_cancelled(sensor.execution, &cancelled, NULL) == POLYGLUE_OK && cancelled);
    CHECK(async_example_sensor_calibrate_take(operation, &result, NULL) == POLYGLUE_CANCELLED);
    polyglue_token rejected = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_sensor_reset_observing(context, owner, token, &rejected) == POLYGLUE_CANCELLED && rejected.ticket == 0);
    uint32_t started = 0;
    CHECK(async_example_sensor_count(owner, &started, NULL) == POLYGLUE_OK && started == 6);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING && sensor.destroys == 0);
    finish_calibration(&sensor, POLYGLUE_CANCELLED);
    CHECK(sensor.destroys == 1);
    CHECK(cancelledWakeup.signals == 1 && cancelledWakeup.destroys == 1);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_release(source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_cancel_token_release(token, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
    return 0;
}
