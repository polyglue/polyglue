#include "sensor-inline.h"

#include "async-example.h"

static polyglue_token callerOperation = POLYGLUE_TOKEN_INIT;

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL calibrate(void* cookie, polyglue_token completion, polyglue_token execution, async_example_reading reading, int16_t offset) {
    (void)cookie;
    const int64_t adjusted = (int64_t)reading.value + offset;

    if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
        async_example_sensor_calibrate_fail(completion, POLYGLUE_INVALID_ARGUMENT);
    } else {
        reading.value = (int32_t)adjusted;
        async_example_sensor_calibrate_complete(completion, reading);
    }

    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    async_example_sensor_reset_complete(completion);
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, uint32_t* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *output = 42;
    return POLYGLUE_OK;
}

static polyglue_status bind_inline_sensor(polyglue_token context, polyglue_token* owner) {
    static const async_example_sensor_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, calibrate, reset, count};
    return async_example_sensor_bind(context, &table, NULL, destroy, owner);
}

int set_inline_sensor(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = bind_inline_sensor(context, &owner);
    }

    if (status == POLYGLUE_OK) {
        status = polyglue_service_set(async_example_sensor_service_key(), owner, NULL);
        polyglue_provider_clear(&owner);
    }

    return status == POLYGLUE_OK ? 0 : 1;
}

int start_c_calibration(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const async_example_reading reading = {1024, 800};
    int failures = 0;
    failures += polyglue_runtime_context(&context, NULL) != POLYGLUE_OK;
    failures += polyglue_service_get(async_example_sensor_service_key(), &owner, NULL) != POLYGLUE_OK;
    failures += async_example_sensor_calibrate(context, owner, reading, 10, &callerOperation) != POLYGLUE_OK;
    failures += polyglue_provider_release(owner, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

int take_c_calibration(void) {
    async_example_reading value = {0, 0};
    int failures = 0;
    failures += async_example_sensor_calibrate_take(callerOperation, &value, NULL) != POLYGLUE_OK;
    failures += value.sensor != 1024 || value.value != 810;
    failures += polyglue_async_operation_release(callerOperation, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
