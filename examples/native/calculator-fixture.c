#include "calculator-fixture.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static polyglue_status POLYGLUE_CALL sum(void* cookie, polyglue_calculator_value_operands input, polyglue_calculator_value_answer* result) {
    (void)cookie;

    if (input.left_value < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    result->value = (int64_t)input.left_value + input.right_value;
    result->nonnegative_right = input.right_value >= 0;
    result->ratio = result->nonnegative_right ? -0.0f : INFINITY;
    result->precision = result->nonnegative_right ? DBL_TRUE_MIN : NAN;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie) {
    (void)cookie;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    unsigned* destructions = cookie;
    ++*destructions;
}

polyglue_status bind_c_fixture(polyglue_token context, unsigned* destructions, polyglue_token* owner) {
    static const polyglue_calculator_interface_calculator_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(polyglue_calculator_interface_calculator_table)},
        sum,
        reset,
    };
    return polyglue_calculator_interface_calculator_bind(context, &table, destructions, destroy, owner);
}

void check_c_consumer(polyglue_token owner) {
    const polyglue_calculator_value_operands input = {INT32_MAX, 23};
    const polyglue_calculator_value_operands invalid = {-1, 7};
    polyglue_calculator_value_answer answer = {0};

    if (polyglue_calculator_call_calculator_sum(owner, input, &answer) != POLYGLUE_OK || answer.value != INT64_C(2147483670) || answer.nonnegative_right != 1 || !signbit(answer.ratio) || answer.precision != DBL_TRUE_MIN) {
        abort();
    }

    if (polyglue_calculator_call_calculator_sum(owner, invalid, &answer) != POLYGLUE_PROVIDER_FAILED || answer.value != 0) {
        abort();
    }

    if (polyglue_calculator_call_calculator_reset(owner) != POLYGLUE_OK) {
        abort();
    }
}
