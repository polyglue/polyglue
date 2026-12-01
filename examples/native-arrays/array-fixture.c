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
    polyglue_token completion;
    polyglue_token execution;
    polyglue_bytes_view label;
    polyglue_arrays_array_float64 readings;
} array_work;

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_arrays_value_packet input, polyglue_submit_polyglue_arrays_call_store_echo submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, input);
}

static polyglue_status POLYGLUE_CALL wide(void* cookie, polyglue_arrays_array_uint64 input, polyglue_submit_polyglue_arrays_call_store_wide submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, input);
}

static polyglue_status POLYGLUE_CALL inspect(void* cookie, polyglue_arrays_optional_array_float32 input, polyglue_submit_polyglue_arrays_call_store_inspect submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;

    if (input.present == 1) {
        return submit(result, polyglue_arrays_result_13_array_float32_array_bool_success(input.value));
    }

    const uint8_t failure[] = {1, 0};
    return submit(result, polyglue_arrays_result_13_array_float32_array_bool_failure((polyglue_arrays_array_bool){failure, 2}));
}

static polyglue_status POLYGLUE_CALL complete_measure(polyglue_token completion, polyglue_token execution, polyglue_arrays_array_float64 readings) {
    CHECK(polyglue_arrays_async_store_measure_complete(completion, readings) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    return polyglue_async_completion_release(completion);
}

static polyglue_status POLYGLUE_CALL measure(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view label, polyglue_arrays_array_float64 readings) {
    CHECK(label.size == 1 && label.data[0] == 'x');
    CHECK(readings.count == 2 && (uintptr_t)readings.data % _Alignof(double) == 0);

    if (cookie != NULL) {
        *(array_work*)cookie = (array_work){completion, execution, label, readings};
        return POLYGLUE_OK;
    }

    return complete_measure(completion, execution, readings);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status bind(polyglue_token context, void* cookie, polyglue_token* owner) {
    static const polyglue_arrays_interface_store_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, wide, inspect, measure};
    return polyglue_arrays_interface_store_bind(context, &table, cookie, destroy, owner);
}

polyglue_status polyglue_fixture_array_bind(polyglue_token context, polyglue_token* owner) {
    return bind(context, NULL, owner);
}

static polyglue_status POLYGLUE_CALL compare_bool(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 2 && values[0] == 1 && values[1] == 0);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL compare_uint64(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const uint64_t* values = view.data;
    CHECK(view.count == 2 && values[0] == UINT64_MAX && values[1] == UINT64_C(9007199254740993));
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL compare_double(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const double* values = view.data;
    CHECK(view.count == 2 && values[0] == 0.5 && values[1] == -8.0);
    return POLYGLUE_OK;
}

int polyglue_fixture_array_check(polyglue_token context, polyglue_token owner) {
    const uint8_t boolean[] = {1, 0, 2};
    const uint8_t label[] = {'x'};
    const float sample = 1.5f;
    polyglue_arrays_value_packet input = {{label, 1}, {boolean, 2}, polyglue_arrays_optional_array_float32_some((polyglue_arrays_array_float32){&sample, 1})};
    polyglue_owned_polyglue_arrays_value_packet result = {0};
    CHECK(polyglue_arrays_call_store_echo(owner, input, &result, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(result.enabled, POLYGLUE_SCALAR_BOOL, compare_bool, NULL) == POLYGLUE_OK && result.samples.present == 1);
    polyglue_owned_polyglue_arrays_value_packet_clear(&result);

    input.enabled.count = 3;
    CHECK(polyglue_arrays_call_store_echo(owner, input, &result, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_value_is_empty(result.enabled));

    const uint64_t wide[] = {UINT64_MAX, UINT64_C(9007199254740993)};
    polyglue_token output = {0};
    CHECK(polyglue_arrays_call_store_wide(owner, (polyglue_arrays_array_uint64){wide, 2}, &output, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(output, POLYGLUE_SCALAR_U64, compare_uint64, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&output);

    polyglue_owned_polyglue_arrays_result_13_array_float32_array_bool inspected = {0};
    CHECK(polyglue_arrays_call_store_inspect(owner, polyglue_arrays_optional_array_float32_none(), &inspected, NULL) == POLYGLUE_OK);
    CHECK(inspected.initialized == 1 && inspected.tag == 1 && polyglue_array_read(inspected.payload.failure, POLYGLUE_SCALAR_BOOL, compare_bool, NULL) == POLYGLUE_OK);
    polyglue_owned_polyglue_arrays_result_13_array_float32_array_bool_clear(&inspected);

    const double readings[] = {0.5, -8.0};
    polyglue_token operation = {0};
    CHECK(polyglue_arrays_call_store_measure(context, owner, (polyglue_bytes_view){label, 1}, (polyglue_arrays_array_float64){readings, 2}, &operation) == POLYGLUE_OK);
    CHECK(polyglue_arrays_async_store_measure_take(operation, &output) == POLYGLUE_OK);
    CHECK(polyglue_array_read(output, POLYGLUE_SCALAR_F64, compare_double, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&output);
    return polyglue_async_operation_release(operation) == POLYGLUE_OK;
}

int polyglue_fixture_array_check_deferred(polyglue_token context) {
    array_work work = {0};
    polyglue_token owner = {0};
    polyglue_token operation = {0};
    polyglue_token output = {0};
    uint8_t label[] = {'x'};
    double readings[] = {0.5, -8.0};

    CHECK(bind(context, &work, &owner) == POLYGLUE_OK);
    CHECK(polyglue_arrays_call_store_measure(context, owner, (polyglue_bytes_view){label, 1}, (polyglue_arrays_array_float64){readings, 2}, &operation) == POLYGLUE_OK);
    CHECK(polyglue_arrays_async_store_measure_take(operation, &output) == POLYGLUE_NOT_READY);
    label[0] = 'y';
    readings[0] = -1.0;
    CHECK(work.label.data[0] == 'x' && work.readings.data[0] == 0.5);
    CHECK(complete_measure(work.completion, work.execution, work.readings) == POLYGLUE_OK);
    CHECK(polyglue_arrays_async_store_measure_take(operation, &output) == POLYGLUE_OK);
    CHECK(polyglue_array_read(output, POLYGLUE_SCALAR_F64, compare_double, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&output);
    return polyglue_async_operation_release(operation) == POLYGLUE_OK && polyglue_provider_release(owner) == POLYGLUE_OK;
}
