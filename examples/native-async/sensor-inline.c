#include "sensor-inline.h"

#include <async-example/reading.h>
#include <async-example/sensor.h>
#include <polyglue/async.h>
#include <polyglue/service.h>

static polyglue_token callerOperation = POLYGLUE_TOKEN_INIT;

static polyglue_status calibrate(void* cookie, async_example_reading reading, int16_t offset, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    const int64_t adjusted = (int64_t)reading.value + offset;

    if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The offset moves the reading out of its range"), details);
    }

    reading.value = (int32_t)adjusted;
    polyglue_async_complete(completion, &reading, sizeof(reading), NULL);
    return polyglue_async_end(completion, details);
}

static polyglue_status reset(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    polyglue_async_complete(completion, NULL, 0, NULL);
    return polyglue_async_end(completion, details);
}

static polyglue_status count(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const uint32_t value = 42;
    return polyglue_submit(reply, &value, sizeof(value), details);
}

int set_inline_sensor(void) {
    static const async_example_sensor_table table = {calibrate, reset, count};
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_status status = async_example_sensor_implement(&table, NULL, NULL, NULL, &sensor, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_service_set(polyglue_service("async_example.Sensor"), sensor, NULL);
        polyglue_provider_clear(&sensor);
    }

    return status == POLYGLUE_OK ? 0 : 1;
}

int start_c_calibration(void) {
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    const async_example_reading reading = {1024, 800};
    int failures = 0;
    failures += polyglue_service_get(polyglue_service("async_example.Sensor"), &sensor, NULL) != POLYGLUE_OK;
    failures += async_example_sensor_calibrate(sensor, reading, 10, &callerOperation, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(sensor, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

int take_c_calibration(void) {
    async_example_reading value = {0, 0};
    int failures = 0;
    failures += polyglue_async_take(callerOperation, &value, sizeof(value), NULL, NULL) != POLYGLUE_OK;
    failures += value.sensor != 1024 || value.value != 810;
    failures += polyglue_async_operation_release(callerOperation, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
