#include "calculator-fixture.h"

#include <calculator/answer.h>
#include <calculator/calculator.h>
#include <calculator/operands.h>
#include <float.h>
#include <math.h>
#include <polyglue/error-details.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static polyglue_status sum(void* cookie, calculator_operands input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;

    if (input.leftValue < 0) {
        return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("Negative operands are rejected"), details);
    }

    const uint8_t nonnegative = input.rightValue >= 0;
    const calculator_answer answer = {(int64_t)input.leftValue + input.rightValue, nonnegative, nonnegative ? -0.0f : INFINITY, nonnegative ? DBL_TRUE_MIN : NAN};
    return polyglue_submit(reply, &answer, sizeof(answer), details);
}

static polyglue_status reset(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return POLYGLUE_OK;
}

static int same_text(polyglue_bytes_view view, const char* text) {
    const size_t size = strlen(text);
    return view.size == size && (size == 0 || memcmp(view.data, text, size) == 0);
}

static void destroy(void* cookie) {
    unsigned* destructions = cookie;
    ++*destructions;
}

polyglue_status bind_c_fixture(unsigned* destructions, polyglue_token* owner) {
    static const calculator_table table = {
        sum,
        reset,
    };
    return calculator_implement(&table, destructions, destroy, NULL, owner, NULL);
}

void check_c_consumer(polyglue_token owner) {
    const calculator_operands input = {INT32_MAX, 23};
    const calculator_operands invalid = {-1, 7};
    calculator_answer answer = {0};

    if (calculator_sum(owner, input, &answer, NULL) != POLYGLUE_OK || answer.value != INT64_C(2147483670) || answer.nonnegativeRight != 1 || !signbit(answer.ratio) || answer.precision != DBL_TRUE_MIN) {
        abort();
    }

    // Both the C and the C++ calculator explain the rejected operands, and the details name the operation that failed.
    polyglue_error_details* details = NULL;

    if (calculator_sum(owner, invalid, &answer, &details) != POLYGLUE_PROVIDER_FAILED || details == NULL) {
        abort();
    }

    if (!same_text(polyglue_error_details_operation(details), "calculator.Calculator.sum") || !same_text(polyglue_error_details_message(details), "Negative operands are rejected")) {
        abort();
    }

    polyglue_error_details_destroy(details);

    if (calculator_reset(owner, NULL) != POLYGLUE_OK) {
        abort();
    }
}
