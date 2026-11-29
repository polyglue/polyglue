#include "polyglue-native.h"

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status PG_CALL calibrate(void* cookie, pg_token completion, pg_token execution, pg_async_example_value_reading reading, int16_t offset) {
    (void)cookie;
    const int64_t adjusted = (int64_t)reading.value + offset;

    if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
        pg_async_example_async_sensor_calibrate_fail(completion, PG_INVALID_ARGUMENT);
    } else {
        reading.value = (int32_t)adjusted;
        pg_async_example_async_sensor_calibrate_complete(completion, reading);
    }

    pg_async_execution_end(execution);
    pg_async_execution_release(execution);
    pg_async_completion_release(completion);
    return PG_OK;
}

static pg_status PG_CALL reset(void* cookie, pg_token completion, pg_token execution) {
    (void)cookie;
    pg_async_example_async_sensor_reset_complete(completion);
    pg_async_execution_end(execution);
    pg_async_execution_release(execution);
    pg_async_completion_release(completion);
    return PG_OK;
}

static pg_status PG_CALL count(void* cookie, uint32_t* output) {
    (void)cookie;
    *output = 42;
    return PG_OK;
}

pg_status bind_inline_sensor(pg_token context, pg_token* owner) {
    static const pg_async_example_interface_sensor_table table = {{PG_ABI_VERSION, sizeof(table)}, calibrate, reset, count};
    return pg_async_example_interface_sensor_bind(context, &table, NULL, destroy, owner);
}
