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

static const polyglue_nominal_lists_enum_mode expectedModes[] = {POLYGLUE_NOMINAL_LISTS_ENUM_MODE_PENDING, POLYGLUE_NOMINAL_LISTS_ENUM_MODE_ACTIVE, POLYGLUE_NOMINAL_LISTS_ENUM_MODE_PENDING};
static const polyglue_nominal_lists_flags_access highMask = POLYGLUE_NOMINAL_LISTS_FLAGS_ACCESS_REMOTE | POLYGLUE_NOMINAL_LISTS_FLAGS_ACCESS_WRITE;
static polyglue_token pendingCompletion;
static polyglue_token pendingExecution;
static polyglue_nominal_lists_list_enum_mode pendingModes;

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_nominal_lists_value_selection input, polyglue_submit_polyglue_nominal_lists_call_choices_echo submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(output, input);
}

static polyglue_status POLYGLUE_CALL report(void* cookie, polyglue_nominal_lists_list_flags_access input, polyglue_submit_polyglue_nominal_lists_call_choices_report submit, void* output, polyglue_error_details** details) {
    (void)details;

    (void)cookie;

    if (input.count == 0) {
        const polyglue_nominal_lists_list_enum_mode result = {expectedModes, 3};
        return submit(output, polyglue_nominal_lists_result_14_list_enum_mode_list_flags_access_success(result));
    }

    polyglue_nominal_lists_flags_access unknown = 4;
    const polyglue_nominal_lists_list_flags_access invalid = {&unknown, 1};
    const polyglue_nominal_lists_list_flags_access result = input.data[0] == POLYGLUE_NOMINAL_LISTS_FLAGS_ACCESS_READ ? invalid : input;
    return submit(output, polyglue_nominal_lists_result_14_list_enum_mode_list_flags_access_failure(result));
}

static polyglue_status POLYGLUE_CALL confirm(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_nominal_lists_list_enum_mode input) {
    (void)cookie;
    CHECK(polyglue_value_is_empty(pendingExecution));
    pendingCompletion = completion;
    pendingExecution = execution;
    pendingModes = input;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status bind_c_choices(polyglue_token context, polyglue_token* owner) {
    static const polyglue_nominal_lists_interface_choices_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, echo, report, confirm};
    return polyglue_nominal_lists_interface_choices_bind(context, &table, NULL, destroy, owner);
}

void finish_c_choices(void) {
    polyglue_status expected = POLYGLUE_OK;
    polyglue_nominal_lists_enum_mode invalid = 0;

    if (pendingModes.count == 0) {
        pendingModes = (polyglue_nominal_lists_list_enum_mode){&invalid, 1};
        expected = POLYGLUE_INVALID_DESCRIPTOR;
    }

    CHECK(polyglue_nominal_lists_async_choices_confirm_complete(pendingCompletion, pendingModes) == expected);
    CHECK(polyglue_async_execution_end(pendingExecution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(pendingExecution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(pendingCompletion) == POLYGLUE_OK);
    pendingExecution = (polyglue_token){0};
}

static polyglue_status POLYGLUE_CALL check_modes(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const polyglue_nominal_lists_enum_mode* data = view.data;
    CHECK(view.count == 3);
    CHECK(data[0] == expectedModes[0] && data[1] == expectedModes[1] && data[2] == expectedModes[2]);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL check_grants(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const polyglue_nominal_lists_flags_access* data = view.data;
    CHECK(view.count == 2 && data[0] == highMask && data[1] == 0);
    return POLYGLUE_OK;
}

void check_c_choices(polyglue_token context, polyglue_token owner, void (*finish)(void)) {
    polyglue_nominal_lists_enum_mode modes[] = {expectedModes[0], expectedModes[1], expectedModes[2]};
    polyglue_nominal_lists_flags_access grants[] = {highMask, 0};
    const polyglue_nominal_lists_list_enum_mode modeView = {modes, 3};
    const polyglue_nominal_lists_list_flags_access grantView = {grants, 2};
    polyglue_nominal_lists_value_selection input = {modeView, polyglue_nominal_lists_optional_list_flags_access_some(grantView)};
    polyglue_owned_polyglue_nominal_lists_value_selection selection = {0};
    CHECK(polyglue_nominal_lists_call_choices_echo(owner, input, &selection, NULL) == POLYGLUE_OK);
    grants[0] = 4;
    CHECK(polyglue_array_read(selection.modes, POLYGLUE_LIST_I32, check_modes, NULL) == POLYGLUE_OK);
    CHECK(selection.grants.present == 1 && polyglue_array_read(selection.grants.value, POLYGLUE_LIST_U32, check_grants, NULL) == POLYGLUE_OK);
    polyglue_owned_polyglue_nominal_lists_value_selection_clear(&selection);
    CHECK(polyglue_nominal_lists_call_choices_echo(owner, input, &selection, NULL) == POLYGLUE_INVALID_ARGUMENT);
    input.grants = polyglue_nominal_lists_optional_list_flags_access_none();
    CHECK(polyglue_nominal_lists_call_choices_echo(owner, input, &selection, NULL) == POLYGLUE_OK && selection.grants.present == 0);
    polyglue_owned_polyglue_nominal_lists_value_selection_clear(&selection);

    polyglue_owned_polyglue_nominal_lists_result_14_list_enum_mode_list_flags_access outcome = {0};
    const polyglue_nominal_lists_list_flags_access empty = {0};
    CHECK(polyglue_nominal_lists_call_choices_report(owner, empty, &outcome, NULL) == POLYGLUE_OK && outcome.tag == 0);
    CHECK(polyglue_array_read(outcome.payload.success, POLYGLUE_LIST_I32, check_modes, NULL) == POLYGLUE_OK);
    polyglue_owned_polyglue_nominal_lists_result_14_list_enum_mode_list_flags_access_clear(&outcome);
    grants[0] = highMask;
    CHECK(polyglue_nominal_lists_call_choices_report(owner, grantView, &outcome, NULL) == POLYGLUE_OK && outcome.tag == 1);
    CHECK(polyglue_array_read(outcome.payload.failure, POLYGLUE_LIST_U32, check_grants, NULL) == POLYGLUE_OK);
    polyglue_owned_polyglue_nominal_lists_result_14_list_enum_mode_list_flags_access_clear(&outcome);

    polyglue_token operation = {0};
    CHECK(polyglue_nominal_lists_call_choices_confirm(context, owner, modeView, &operation) == POLYGLUE_OK);
    modes[0] = 0;

    if (finish != NULL) {
        finish();
    }

    polyglue_token result = {0};
    CHECK(polyglue_nominal_lists_async_choices_confirm_take(operation, &result) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_array_read(result, POLYGLUE_LIST_I32, check_modes, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&result);
    operation = (polyglue_token){0};
    CHECK(polyglue_nominal_lists_call_choices_confirm(context, owner, modeView, &operation) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(operation));

    if (finish != NULL) {
        grants[0] = POLYGLUE_NOMINAL_LISTS_FLAGS_ACCESS_READ;
        CHECK(polyglue_nominal_lists_call_choices_report(owner, grantView, &outcome, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
        CHECK(outcome.initialized == 0);
        CHECK(polyglue_nominal_lists_call_choices_confirm(context, owner, (polyglue_nominal_lists_list_enum_mode){0}, &operation) == POLYGLUE_OK);
        finish();
        CHECK(polyglue_nominal_lists_async_choices_confirm_take(operation, &result) == POLYGLUE_INVALID_DESCRIPTOR);
        CHECK(polyglue_value_is_empty(result) && polyglue_async_operation_release(operation) == POLYGLUE_OK);
    }
}
