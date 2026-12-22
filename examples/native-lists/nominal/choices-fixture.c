#include "choices-fixture.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                         \
    do {                                                                                         \
        if (!(condition)) {                                                                      \
            fprintf(stderr, "Nominal list check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                             \
        }                                                                                        \
    } while (0)

static const nominal_lists_availability expectedAvailabilities[] = {NOMINAL_LISTS_AVAILABILITY_PENDING, NOMINAL_LISTS_AVAILABILITY_ACTIVE, NOMINAL_LISTS_AVAILABILITY_PENDING};
static const nominal_lists_sharing highMask = NOMINAL_LISTS_SHARING_REMOTE | NOMINAL_LISTS_SHARING_WRITE;
static polyglue_token pendingCompletion;
static polyglue_token pendingExecution;
static nominal_lists_list_availability pendingAvailabilities;

static polyglue_status POLYGLUE_CALL echo(void* cookie, nominal_lists_selection input, nominal_lists_choices_echo_submit submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(output, input);
}

static polyglue_status POLYGLUE_CALL report(void* cookie, nominal_lists_list_sharing input, nominal_lists_choices_report_submit submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;

    if (input.count == 0) {
        const nominal_lists_list_availability result = {expectedAvailabilities, 3};
        return submit(output, nominal_lists_result_17_list_availability_list_sharing_success(result));
    }

    nominal_lists_sharing unknown = 4;
    const nominal_lists_list_sharing invalid = {&unknown, 1};
    const nominal_lists_list_sharing result = input.data[0] == NOMINAL_LISTS_SHARING_READ ? invalid : input;
    return submit(output, nominal_lists_result_17_list_availability_list_sharing_failure(result));
}

static polyglue_status POLYGLUE_CALL confirm(void* cookie, polyglue_token completion, polyglue_token execution, nominal_lists_list_availability input) {
    (void)cookie;
    CHECK(polyglue_value_is_empty(pendingExecution));
    pendingCompletion = completion;
    pendingExecution = execution;
    pendingAvailabilities = input;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status bind_c_choices(polyglue_token context, polyglue_token* owner) {
    static const nominal_lists_choices_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, report, confirm};
    return nominal_lists_choices_bind(context, &table, NULL, destroy, owner);
}

void finish_c_choices(void) {
    polyglue_status expected = POLYGLUE_OK;
    nominal_lists_availability invalid = 0;

    if (pendingAvailabilities.count == 0) {
        pendingAvailabilities = (nominal_lists_list_availability){&invalid, 1};
        expected = POLYGLUE_INVALID_DESCRIPTOR;
    }

    CHECK(nominal_lists_choices_confirm_complete(pendingCompletion, pendingAvailabilities) == expected);
    CHECK(polyglue_async_execution_end(pendingExecution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(pendingExecution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(pendingCompletion, NULL) == POLYGLUE_OK);
    pendingExecution = (polyglue_token){0};
}

static polyglue_status POLYGLUE_CALL check_availabilities(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const nominal_lists_availability* data = view.data;
    CHECK(view.count == 3);
    CHECK(data[0] == expectedAvailabilities[0] && data[1] == expectedAvailabilities[1] && data[2] == expectedAvailabilities[2]);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL check_grants(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const nominal_lists_sharing* data = view.data;
    CHECK(view.count == 2 && data[0] == highMask && data[1] == 0);
    return POLYGLUE_OK;
}

void check_c_choices(polyglue_token context, polyglue_token owner, void (*finish)(void)) {
    nominal_lists_availability availabilities[] = {expectedAvailabilities[0], expectedAvailabilities[1], expectedAvailabilities[2]};
    nominal_lists_sharing grants[] = {highMask, 0};
    const nominal_lists_list_availability availabilityView = {availabilities, 3};
    const nominal_lists_list_sharing grantView = {grants, 2};
    nominal_lists_selection input = {availabilityView, nominal_lists_optional_list_sharing_some(grantView)};
    nominal_lists_selection_owned selection = {0};
    CHECK(nominal_lists_choices_echo(owner, input, &selection, NULL) == POLYGLUE_OK);
    grants[0] = 4;
    CHECK(polyglue_array_read(selection.availabilities, POLYGLUE_LIST_I32, check_availabilities, NULL, NULL) == POLYGLUE_OK);
    CHECK(selection.grants.present == 1 && polyglue_array_read(selection.grants.value, POLYGLUE_LIST_U32, check_grants, NULL, NULL) == POLYGLUE_OK);
    nominal_lists_selection_owned_clear(&selection);
    CHECK(nominal_lists_choices_echo(owner, input, &selection, NULL) == POLYGLUE_INVALID_ARGUMENT);
    input.grants = nominal_lists_optional_list_sharing_none();
    CHECK(nominal_lists_choices_echo(owner, input, &selection, NULL) == POLYGLUE_OK && selection.grants.present == 0);
    nominal_lists_selection_owned_clear(&selection);

    nominal_lists_result_17_list_availability_list_sharing_owned outcome = {0};
    const nominal_lists_list_sharing empty = {0};
    CHECK(nominal_lists_choices_report(owner, empty, &outcome, NULL) == POLYGLUE_OK && outcome.tag == 0);
    CHECK(polyglue_array_read(outcome.payload.success, POLYGLUE_LIST_I32, check_availabilities, NULL, NULL) == POLYGLUE_OK);
    nominal_lists_result_17_list_availability_list_sharing_owned_clear(&outcome);
    grants[0] = highMask;
    CHECK(nominal_lists_choices_report(owner, grantView, &outcome, NULL) == POLYGLUE_OK && outcome.tag == 1);
    CHECK(polyglue_array_read(outcome.payload.failure, POLYGLUE_LIST_U32, check_grants, NULL, NULL) == POLYGLUE_OK);
    nominal_lists_result_17_list_availability_list_sharing_owned_clear(&outcome);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_confirm(context, owner, availabilityView, &operation) == POLYGLUE_OK);
    availabilities[0] = 0;

    if (finish != NULL) {
        finish();
    }

    polyglue_token result = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_confirm_take(operation, &result, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(result, POLYGLUE_LIST_I32, check_availabilities, NULL, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&result);
    operation = (polyglue_token){0};
    CHECK(nominal_lists_choices_confirm(context, owner, availabilityView, &operation) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(operation));

    if (finish != NULL) {
        grants[0] = NOMINAL_LISTS_SHARING_READ;
        CHECK(nominal_lists_choices_report(owner, grantView, &outcome, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
        CHECK(outcome.initialized == 0);
        CHECK(nominal_lists_choices_confirm(context, owner, (nominal_lists_list_availability){0}, &operation) == POLYGLUE_OK);
        finish();
        CHECK(nominal_lists_choices_confirm_take(operation, &result, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
        CHECK(polyglue_value_is_empty(result) && polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    }
}
