#include "polyglue-native.h"

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL calibrate(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_async_example_value_reading reading, int16_t offset) {
    (void)cookie;
    const int64_t adjusted = (int64_t)reading.value + offset;

    if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
        polyglue_async_example_async_sensor_calibrate_fail(completion, POLYGLUE_INVALID_ARGUMENT);
    } else {
        reading.value = (int32_t)adjusted;
        polyglue_async_example_async_sensor_calibrate_complete(completion, reading);
    }

    polyglue_async_execution_end(execution);
    polyglue_async_execution_release(execution);
    polyglue_async_completion_release(completion);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    polyglue_async_example_async_sensor_reset_complete(completion);
    polyglue_async_execution_end(execution);
    polyglue_async_execution_release(execution);
    polyglue_async_completion_release(completion);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, uint32_t* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *output = 42;
    return POLYGLUE_OK;
}

polyglue_status bind_inline_sensor(polyglue_token context, polyglue_token* owner) {
    static const polyglue_async_example_interface_sensor_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, calibrate, reset, count};
    return polyglue_async_example_interface_sensor_bind(context, &table, NULL, destroy, owner);
}

/* Puts the C sensor in its service slot, where any language reaches it. */
polyglue_status set_inline_sensor(void) {
    polyglue_token context = {0};
    polyglue_token owner = {0};
    polyglue_status status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = bind_inline_sensor(context, &owner);
    }

    if (status == POLYGLUE_OK) {
        status = polyglue_service_set(polyglue_async_example_interface_sensor_service_key(), owner);
        polyglue_provider_clear(&owner);
    }

    return status;
}
