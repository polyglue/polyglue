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

static const pg_nominal_lists_enum_mode expected_modes[] = {PG_NOMINAL_LISTS_ENUM_MODE_PENDING, PG_NOMINAL_LISTS_ENUM_MODE_ACTIVE, PG_NOMINAL_LISTS_ENUM_MODE_PENDING};
static const pg_nominal_lists_flags_access high_mask = PG_NOMINAL_LISTS_FLAGS_ACCESS_REMOTE | PG_NOMINAL_LISTS_FLAGS_ACCESS_WRITE;
static pg_token pending_completion;
static pg_token pending_execution;
static pg_nominal_lists_list_enum_mode pending_modes;

static pg_status PG_CALL echo(void* cookie, pg_nominal_lists_value_selection input, polyglue_submit_pg_nominal_lists_call_choices_echo submit, void* output) {
    (void)cookie;
    return submit(output, input);
}

static pg_status PG_CALL report(void* cookie, pg_nominal_lists_list_flags_access input, polyglue_submit_pg_nominal_lists_call_choices_report submit, void* output) {
    (void)cookie;

    if (input.count == 0) {
        const pg_nominal_lists_list_enum_mode result = {expected_modes, 3};
        return submit(output, pg_nominal_lists_result_14_list_enum_mode_list_flags_access_success(result));
    }

    pg_nominal_lists_flags_access unknown = 4;
    const pg_nominal_lists_list_flags_access invalid = {&unknown, 1};
    const pg_nominal_lists_list_flags_access result = input.data[0] == PG_NOMINAL_LISTS_FLAGS_ACCESS_READ ? invalid : input;
    return submit(output, pg_nominal_lists_result_14_list_enum_mode_list_flags_access_failure(result));
}

static pg_status PG_CALL confirm(void* cookie, pg_token completion, pg_token execution, pg_nominal_lists_list_enum_mode input) {
    (void)cookie;
    CHECK(pg_value_is_empty(pending_execution));
    pending_completion = completion;
    pending_execution = execution;
    pending_modes = input;
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

pg_status bind_c_choices(pg_token context, pg_token* owner) {
    static const pg_nominal_lists_interface_choices_table table = {{PG_ABI_VERSION, sizeof(table)}, echo, report, confirm};
    return pg_nominal_lists_interface_choices_bind(context, &table, NULL, destroy, owner);
}

void finish_c_choices(void) {
    pg_status expected = PG_OK;
    pg_nominal_lists_enum_mode invalid = 0;

    if (pending_modes.count == 0) {
        pending_modes = (pg_nominal_lists_list_enum_mode){&invalid, 1};
        expected = PG_INVALID_DESCRIPTOR;
    }

    CHECK(pg_nominal_lists_async_choices_confirm_complete(pending_completion, pending_modes) == expected);
    CHECK(pg_async_execution_end(pending_execution) == PG_OK);
    CHECK(pg_async_execution_release(pending_execution) == PG_OK);
    CHECK(pg_async_completion_release(pending_completion) == PG_OK);
    pending_execution = (pg_token){0};
}

static pg_status PG_CALL check_modes(void* cookie, pg_array_view view) {
    (void)cookie;
    const pg_nominal_lists_enum_mode* data = view.data;
    CHECK(view.count == 3);
    CHECK(data[0] == expected_modes[0] && data[1] == expected_modes[1] && data[2] == expected_modes[2]);
    return PG_OK;
}

static pg_status PG_CALL check_grants(void* cookie, pg_array_view view) {
    (void)cookie;
    const pg_nominal_lists_flags_access* data = view.data;
    CHECK(view.count == 2 && data[0] == high_mask && data[1] == 0);
    return PG_OK;
}

void check_c_choices(pg_token context, pg_token owner, void (*finish)(void)) {
    pg_nominal_lists_enum_mode modes[] = {expected_modes[0], expected_modes[1], expected_modes[2]};
    pg_nominal_lists_flags_access grants[] = {high_mask, 0};
    const pg_nominal_lists_list_enum_mode mode_view = {modes, 3};
    const pg_nominal_lists_list_flags_access grant_view = {grants, 2};
    pg_nominal_lists_value_selection input = {mode_view, pg_nominal_lists_optional_list_flags_access_some(grant_view)};
    polyglue_owned_pg_nominal_lists_value_selection selection = {0};
    CHECK(pg_nominal_lists_call_choices_echo(owner, input, &selection) == PG_OK);
    grants[0] = 4;
    CHECK(pg_array_read(selection.modes, PG_LIST_I32, check_modes, NULL) == PG_OK);
    CHECK(selection.grants.present == 1 && pg_array_read(selection.grants.value, PG_LIST_U32, check_grants, NULL) == PG_OK);
    polyglue_owned_pg_nominal_lists_value_selection_clear(&selection);
    CHECK(pg_nominal_lists_call_choices_echo(owner, input, &selection) == PG_INVALID_ARGUMENT);
    input.grants = pg_nominal_lists_optional_list_flags_access_none();
    CHECK(pg_nominal_lists_call_choices_echo(owner, input, &selection) == PG_OK && selection.grants.present == 0);
    polyglue_owned_pg_nominal_lists_value_selection_clear(&selection);

    polyglue_owned_pg_nominal_lists_result_14_list_enum_mode_list_flags_access outcome = {0};
    const pg_nominal_lists_list_flags_access empty = {0};
    CHECK(pg_nominal_lists_call_choices_report(owner, empty, &outcome) == PG_OK && outcome.tag == 0);
    CHECK(pg_array_read(outcome.payload.success, PG_LIST_I32, check_modes, NULL) == PG_OK);
    polyglue_owned_pg_nominal_lists_result_14_list_enum_mode_list_flags_access_clear(&outcome);
    grants[0] = high_mask;
    CHECK(pg_nominal_lists_call_choices_report(owner, grant_view, &outcome) == PG_OK && outcome.tag == 1);
    CHECK(pg_array_read(outcome.payload.failure, PG_LIST_U32, check_grants, NULL) == PG_OK);
    polyglue_owned_pg_nominal_lists_result_14_list_enum_mode_list_flags_access_clear(&outcome);

    pg_token operation = {0};
    CHECK(pg_nominal_lists_call_choices_confirm(context, owner, mode_view, &operation) == PG_OK);
    modes[0] = 0;

    if (finish != NULL) {
        finish();
    }

    pg_token result = {0};
    CHECK(pg_nominal_lists_async_choices_confirm_take(operation, &result) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_array_read(result, PG_LIST_I32, check_modes, NULL) == PG_OK);
    pg_value_clear(&result);
    operation = (pg_token){0};
    CHECK(pg_nominal_lists_call_choices_confirm(context, owner, mode_view, &operation) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(operation));

    if (finish != NULL) {
        grants[0] = PG_NOMINAL_LISTS_FLAGS_ACCESS_READ;
        CHECK(pg_nominal_lists_call_choices_report(owner, grant_view, &outcome) == PG_INVALID_DESCRIPTOR);
        CHECK(outcome.initialized == 0);
        CHECK(pg_nominal_lists_call_choices_confirm(context, owner, (pg_nominal_lists_list_enum_mode){0}, &operation) == PG_OK);
        finish();
        CHECK(pg_nominal_lists_async_choices_confirm_take(operation, &result) == PG_INVALID_DESCRIPTOR);
        CHECK(pg_value_is_empty(result) && pg_async_operation_release(operation) == PG_OK);
    }
}
