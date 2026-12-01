#include "calculator-fixture.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static polyglue_status POLYGLUE_CALL sum(void* cookie, polyglue_calculator_value_operands input, polyglue_calculator_value_answer* result, polyglue_error_details** details) {
    (void)cookie;

    if (input.leftValue < 0) {
        polyglue_error_details_publish(details, POLYGLUE_PROVIDER_FAILED, polyglue_error_text("calculator.Calculator.sum"), polyglue_error_text("provider"), polyglue_error_text("Negative operands are rejected"));
        return POLYGLUE_PROVIDER_FAILED;
    }

    result->value = (int64_t)input.leftValue + input.rightValue;
    result->nonnegativeRight = input.rightValue >= 0;
    result->ratio = result->nonnegativeRight ? -0.0f : INFINITY;
    result->precision = result->nonnegativeRight ? DBL_TRUE_MIN : NAN;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return POLYGLUE_OK;
}

static int same_text(polyglue_bytes_view view, const char* text) {
    const size_t size = strlen(text);
    return view.size == size && (size == 0 || memcmp(view.data, text, size) == 0);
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

    if (polyglue_calculator_call_calculator_sum(owner, input, &answer, NULL) != POLYGLUE_OK || answer.value != INT64_C(2147483670) || answer.nonnegativeRight != 1 || !signbit(answer.ratio) || answer.precision != DBL_TRUE_MIN) {
        abort();
    }

    // Both the C and the C++ calculator explain the rejected operands, and the details name the operation that failed.
    polyglue_error_details* details = NULL;

    if (polyglue_calculator_call_calculator_sum(owner, invalid, &answer, &details) != POLYGLUE_PROVIDER_FAILED || answer.value != 0 || details == NULL) {
        abort();
    }

    if (!same_text(polyglue_error_details_operation(details), "calculator.Calculator.sum") || !same_text(polyglue_error_details_message(details), "Negative operands are rejected")) {
        abort();
    }

    polyglue_error_details_destroy(details);

    if (polyglue_calculator_call_calculator_reset(owner, NULL) != POLYGLUE_OK) {
        abort();
    }
}
