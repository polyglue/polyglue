#include <async-example/reading.h>
#include <async-example/sensor.h>
#include <polyglue/async.h>
#include <polyglue/error-details.h>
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

typedef struct Sensor {
    polyglue_completion completion;
    async_example_reading reading;
    uint32_t starts;
    uint32_t destroys;
} Sensor;

typedef struct Wakeup {
    unsigned signals;
    unsigned destroys;
} Wakeup;

static void signal_ready(void* data) {
    Wakeup* wakeup = data;
    wakeup->signals += 1;
}

static void destroy_wakeup(void* data) {
    Wakeup* wakeup = data;
    wakeup->destroys += 1;
}

static polyglue_status begin_calibration(void* cookie, async_example_reading input, int16_t offset, polyglue_completion completion, polyglue_error_details** details) {
    Sensor* sensor = cookie;
    sensor->starts += 1;

    if (offset < 0) {
        return polyglue_fail(POLYGLUE_SCHEDULER_REJECTED, polyglue_text("The sensor takes no more work"), details);
    }

    sensor->completion = completion;
    sensor->reading = (async_example_reading){input.sensor, input.value - offset};
    return POLYGLUE_OK;
}

static polyglue_status reset(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    Sensor* sensor = cookie;
    sensor->starts += 1;
    const async_example_reading wrongResult = {0};
    CHECK(polyglue_async_complete(completion, &wrongResult, sizeof(wrongResult), NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_fail(completion, POLYGLUE_OK, polyglue_text(""), NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_complete(completion, NULL, 0, NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, NULL);
}

static polyglue_status count(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const Sensor* sensor = cookie;
    return polyglue_submit(reply, &sensor->starts, sizeof(sensor->starts), details);
}

static void destroy_sensor(void* cookie) {
    Sensor* sensor = cookie;
    sensor->destroys += 1;
}

static void finish_calibration(const Sensor* sensor, polyglue_status expected) {
    CHECK(polyglue_async_complete(sensor->completion, NULL, 0, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_complete(sensor->completion, &sensor->reading, sizeof(sensor->reading), NULL) == expected);
    CHECK(polyglue_async_end(sensor->completion, NULL) == POLYGLUE_OK);
}

int main(void) {
    static const async_example_sensor_table table = {begin_calibration, reset, count};
    static const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    Sensor sensor = {0};
    polyglue_token self = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    async_example_reading result = {0};
    async_example_reading reading = {UINT64_MAX - 2, 781};
    CHECK(async_example_sensor_implement(&table, &sensor, destroy_sensor, NULL, &self, NULL) == POLYGLUE_OK);

    CHECK(async_example_sensor_calibrate(self, reading, 58, &operation, NULL) == POLYGLUE_OK);
    reading.value = 0;
    CHECK(async_example_sensor_calibrate(self, reading, 0, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_take(operation, NULL, 0, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_NOT_READY);
    Wakeup deferred = {0};
    polyglue_notification notification = {&deferred, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK && notification.data == NULL);
    CHECK(deferred.signals == 0 && deferred.destroys == 0);
    finish_calibration(&sensor, POLYGLUE_OK);
    CHECK(deferred.signals == 1 && deferred.destroys == 1);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_OK);
    CHECK(result.sensor == UINT64_MAX - 2 && result.value == 723);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    CHECK(async_example_sensor_reset(self, &operation, NULL) == POLYGLUE_OK);
    Wakeup immediate = {0};
    notification = (polyglue_notification){&immediate, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK);
    CHECK(immediate.signals == 1 && immediate.destroys == 1);
    CHECK(polyglue_async_take(operation, NULL, 0, NULL, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    // A failure reaches the caller with the operation, the phase and the message of the implementation.
    polyglue_error_details* received = NULL;
    operation = empty;
    CHECK(async_example_sensor_calibrate(self, reading, 0, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_fail(sensor.completion, POLYGLUE_PROVIDER_FAILED, polyglue_text("The sensor is not calibrated"), NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_end(sensor.completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, &received) == POLYGLUE_PROVIDER_FAILED);
    CHECK(result.value == 723 && received != NULL && polyglue_error_details_code(received) == POLYGLUE_PROVIDER_FAILED);
    const polyglue_bytes_view message = polyglue_error_details_message(received);
    const polyglue_bytes_view name = polyglue_error_details_operation(received);
    CHECK(message.size == 28 && memcmp(message.data, "The sensor is not calibrated", 28) == 0);
    CHECK(name.size == 30 && memcmp(name.data, "async_example.Sensor.calibrate", 30) == 0);
    polyglue_error_details_destroy(received);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    CHECK(async_example_sensor_calibrate(self, reading, -1, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_SCHEDULER_REJECTED);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    // A call that ends without a result fails.
    operation = empty;
    CHECK(async_example_sensor_calibrate(self, reading, 0, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_end(sensor.completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_PROVIDER_FAILED);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    CHECK(async_example_sensor_calibrate(self, reading, 0, &operation, NULL) == POLYGLUE_OK);
    Wakeup cancelledWakeup = {0};
    Wakeup stopped = {0};
    notification = (polyglue_notification){&cancelledWakeup, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_watch(operation, &notification, NULL) == POLYGLUE_OK);
    notification = (polyglue_notification){&stopped, signal_ready, destroy_wakeup};
    CHECK(polyglue_async_on_cancel(sensor.completion, &notification, NULL) == POLYGLUE_OK && stopped.signals == 0);
    CHECK(polyglue_async_cancel(operation, NULL) == POLYGLUE_OK);
    CHECK(cancelledWakeup.signals == 1 && cancelledWakeup.destroys == 1 && stopped.signals == 1 && stopped.destroys == 1);
    uint8_t cancelled = 0;
    CHECK(polyglue_async_cancelled(sensor.completion, &cancelled, NULL) == POLYGLUE_OK && cancelled);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), NULL, NULL) == POLYGLUE_CANCELLED);
    uint32_t started = 0;
    CHECK(async_example_sensor_count(self, &started, NULL) == POLYGLUE_OK && started == 6);

    // The running call keeps its sensor until it ends.
    CHECK(polyglue_provider_release(self, NULL) == POLYGLUE_OK && sensor.destroys == 0);
    finish_calibration(&sensor, POLYGLUE_CANCELLED);
    CHECK(sensor.destroys == 1);
    CHECK(cancelledWakeup.signals == 1 && cancelledWakeup.destroys == 1);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    return 0;
}
