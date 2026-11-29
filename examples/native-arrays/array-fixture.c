#include "array-fixture.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                  \
    do {                                                                                  \
        if (!(condition)) {                                                               \
            fprintf(stderr, "Array check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                      \
        }                                                                                 \
    } while (0)

typedef struct array_work {
    pg_token completion;
    pg_token execution;
    pg_bytes_view label;
    pg_arrays_array_float64 readings;
} array_work;

static pg_status PG_CALL echo(void* cookie, pg_arrays_value_packet input, polyglue_submit_pg_arrays_call_store_echo submit, void* result) {
    (void)cookie;
    return submit(result, input);
}

static pg_status PG_CALL wide(void* cookie, pg_arrays_array_uint64 input, polyglue_submit_pg_arrays_call_store_wide submit, void* result) {
    (void)cookie;
    return submit(result, input);
}

static pg_status PG_CALL inspect(void* cookie, pg_arrays_optional_array_float32 input, polyglue_submit_pg_arrays_call_store_inspect submit, void* result) {
    (void)cookie;

    if (input.present == 1) {
        return submit(result, pg_arrays_result_13_array_float32_array_bool_success(input.value));
    }

    const uint8_t failure[] = {1, 0};
    return submit(result, pg_arrays_result_13_array_float32_array_bool_failure((pg_arrays_array_bool){failure, 2}));
}

static pg_status PG_CALL complete_measure(pg_token completion, pg_token execution, pg_arrays_array_float64 readings) {
    CHECK(pg_arrays_async_store_measure_complete(completion, readings) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    return pg_async_completion_release(completion);
}

static pg_status PG_CALL measure(void* cookie, pg_token completion, pg_token execution, pg_bytes_view label, pg_arrays_array_float64 readings) {
    CHECK(label.size == 1 && label.data[0] == 'x');
    CHECK(readings.count == 2 && (uintptr_t)readings.data % _Alignof(double) == 0);

    if (cookie != NULL) {
        *(array_work*)cookie = (array_work){completion, execution, label, readings};
        return PG_OK;
    }

    return complete_measure(completion, execution, readings);
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status bind(pg_token context, void* cookie, pg_token* owner) {
    static const pg_arrays_interface_store_table table = {{PG_ABI_VERSION, sizeof(table)}, echo, wide, inspect, measure};
    return pg_arrays_interface_store_bind(context, &table, cookie, destroy, owner);
}

pg_status pg_fixture_array_bind(pg_token context, pg_token* owner) {
    return bind(context, NULL, owner);
}

static pg_status PG_CALL compare_bool(void* cookie, pg_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 2 && values[0] == 1 && values[1] == 0);
    return PG_OK;
}

static pg_status PG_CALL compare_uint64(void* cookie, pg_array_view view) {
    (void)cookie;
    const uint64_t* values = view.data;
    CHECK(view.count == 2 && values[0] == UINT64_MAX && values[1] == UINT64_C(9007199254740993));
    return PG_OK;
}

static pg_status PG_CALL compare_double(void* cookie, pg_array_view view) {
    (void)cookie;
    const double* values = view.data;
    CHECK(view.count == 2 && values[0] == 0.5 && values[1] == -8.0);
    return PG_OK;
}

int pg_fixture_array_check(pg_token context, pg_token owner) {
    const uint8_t boolean[] = {1, 0, 2};
    const uint8_t label[] = {'x'};
    const float sample = 1.5f;
    pg_arrays_value_packet input = {{label, 1}, {boolean, 2}, pg_arrays_optional_array_float32_some((pg_arrays_array_float32){&sample, 1})};
    polyglue_owned_pg_arrays_value_packet result = {0};
    CHECK(pg_arrays_call_store_echo(owner, input, &result) == PG_OK);
    CHECK(pg_array_read(result.enabled, PG_SCALAR_BOOL, compare_bool, NULL) == PG_OK && result.samples.present == 1);
    polyglue_owned_pg_arrays_value_packet_clear(&result);

    input.enabled.count = 3;
    CHECK(pg_arrays_call_store_echo(owner, input, &result) == PG_INVALID_ARGUMENT && pg_value_is_empty(result.enabled));

    const uint64_t wide[] = {UINT64_MAX, UINT64_C(9007199254740993)};
    pg_token output = {0};
    CHECK(pg_arrays_call_store_wide(owner, (pg_arrays_array_uint64){wide, 2}, &output) == PG_OK);
    CHECK(pg_array_read(output, PG_SCALAR_U64, compare_uint64, NULL) == PG_OK);
    pg_value_clear(&output);

    polyglue_owned_pg_arrays_result_13_array_float32_array_bool inspected = {0};
    CHECK(pg_arrays_call_store_inspect(owner, pg_arrays_optional_array_float32_none(), &inspected) == PG_OK);
    CHECK(inspected.initialized == 1 && inspected.tag == 1 && pg_array_read(inspected.payload.failure, PG_SCALAR_BOOL, compare_bool, NULL) == PG_OK);
    polyglue_owned_pg_arrays_result_13_array_float32_array_bool_clear(&inspected);

    const double readings[] = {0.5, -8.0};
    pg_token operation = {0};
    CHECK(pg_arrays_call_store_measure(context, owner, (pg_bytes_view){label, 1}, (pg_arrays_array_float64){readings, 2}, &operation) == PG_OK);
    CHECK(pg_arrays_async_store_measure_take(operation, &output) == PG_OK);
    CHECK(pg_array_read(output, PG_SCALAR_F64, compare_double, NULL) == PG_OK);
    pg_value_clear(&output);
    return pg_async_operation_release(operation) == PG_OK;
}

int pg_fixture_array_check_deferred(pg_token context) {
    array_work work = {0};
    pg_token owner = {0};
    pg_token operation = {0};
    pg_token output = {0};
    uint8_t label[] = {'x'};
    double readings[] = {0.5, -8.0};

    CHECK(bind(context, &work, &owner) == PG_OK);
    CHECK(pg_arrays_call_store_measure(context, owner, (pg_bytes_view){label, 1}, (pg_arrays_array_float64){readings, 2}, &operation) == PG_OK);
    CHECK(pg_arrays_async_store_measure_take(operation, &output) == PG_NOT_READY);
    label[0] = 'y';
    readings[0] = -1.0;
    CHECK(work.label.data[0] == 'x' && work.readings.data[0] == 0.5);
    CHECK(complete_measure(work.completion, work.execution, work.readings) == PG_OK);
    CHECK(pg_arrays_async_store_measure_take(operation, &output) == PG_OK);
    CHECK(pg_array_read(output, PG_SCALAR_F64, compare_double, NULL) == PG_OK);
    pg_value_clear(&output);
    return pg_async_operation_release(operation) == PG_OK && pg_provider_release(owner) == PG_OK;
}
