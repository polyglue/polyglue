#include "calculator-fixture.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static pg_status PG_CALL sum(void* cookie, pg_calculator_value_operands input, pg_calculator_value_answer* result) {
    (void)cookie;

    if (input.left_value < 0) {
        return PG_PROVIDER_FAILED;
    }

    result->value = (int64_t)input.left_value + input.right_value;
    result->nonnegative_right = input.right_value >= 0;
    result->ratio = result->nonnegative_right ? -0.0f : INFINITY;
    result->precision = result->nonnegative_right ? DBL_TRUE_MIN : NAN;
    return PG_OK;
}

static pg_status PG_CALL reset(void* cookie) {
    (void)cookie;
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    unsigned* destructions = cookie;
    ++*destructions;
}

pg_status bind_c_fixture(pg_token context, unsigned* destructions, pg_token* owner) {
    static const pg_calculator_interface_calculator_table table = {
        {PG_ABI_VERSION, sizeof(pg_calculator_interface_calculator_table)},
        sum,
        reset,
    };
    return pg_calculator_interface_calculator_bind(context, &table, destructions, destroy, owner);
}

void check_c_consumer(pg_token owner) {
    const pg_calculator_value_operands input = {INT32_MAX, 23};
    const pg_calculator_value_operands invalid = {-1, 7};
    pg_calculator_value_answer answer = {0};

    if (pg_calculator_call_calculator_sum(owner, input, &answer) != PG_OK || answer.value != INT64_C(2147483670) || answer.nonnegative_right != 1 || !signbit(answer.ratio) || answer.precision != DBL_TRUE_MIN) {
        abort();
    }

    if (pg_calculator_call_calculator_sum(owner, invalid, &answer) != PG_PROVIDER_FAILED || answer.value != 0) {
        abort();
    }

    if (pg_calculator_call_calculator_reset(owner) != PG_OK) {
        abort();
    }
}
