#include "choices-fixture.h"

#include <nominal-lists/choices.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                         \
    do {                                                                                         \
        if (!(condition)) {                                                                      \
            fprintf(stderr, "Nominal list check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                             \
        }                                                                                        \
    } while (0)

typedef struct choices_work {
    int active;
    polyglue_completion completion;
    polyglue_list availabilities;
} choices_work;

static const nominal_lists_availability expectedAvailabilities[] = {NOMINAL_LISTS_AVAILABILITY_PENDING, NOMINAL_LISTS_AVAILABILITY_ACTIVE, NOMINAL_LISTS_AVAILABILITY_PENDING};
static const nominal_lists_sharing expectedGrants[] = {NOMINAL_LISTS_SHARING_REMOTE | NOMINAL_LISTS_SHARING_WRITE, 0};
static choices_work pending;

static polyglue_status echo(void* cookie, nominal_lists_selection input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &input, sizeof(input), details);
}

/* The choices refuse every grant, and a first grant to read makes them answer with a bit that no flag has. */
static polyglue_status report(void* cookie, polyglue_list input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    static const nominal_lists_sharing unknown = 4;
    const polyglue_list accepted = {expectedAvailabilities, 3};
    const polyglue_list invalid = {&unknown, 1};
    polyglue_result result = {0, &accepted};

    if (input.count != 0) {
        const nominal_lists_sharing* grants = input.items;
        result = (polyglue_result){1, grants[0] == NOMINAL_LISTS_SHARING_READ ? &invalid : &input};
    }

    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status confirm(void* cookie, polyglue_list input, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    CHECK(!pending.active);
    pending = (choices_work){1, completion, input};
    return POLYGLUE_OK;
}

polyglue_status create_c_choices(polyglue_token* choices) {
    static const nominal_lists_choices_table table = {echo, report, confirm};
    return nominal_lists_choices_implement(&table, NULL, NULL, NULL, choices, NULL);
}

void finish_c_choices(void) {
    static const nominal_lists_availability unknown = 0;
    CHECK(pending.active);
    const int empty = pending.availabilities.count == 0;
    const polyglue_list result = empty ? (polyglue_list){&unknown, 1} : pending.availabilities;
    CHECK(polyglue_async_complete(pending.completion, &result, sizeof(result), NULL) == (empty ? POLYGLUE_INVALID_DESCRIPTOR : POLYGLUE_OK));
    CHECK(polyglue_async_end(pending.completion, NULL) == POLYGLUE_OK);
    pending = (choices_work){0};
}

static int same_availabilities(polyglue_list list) {
    return list.count == 3 && memcmp(list.items, expectedAvailabilities, sizeof(expectedAvailabilities)) == 0;
}

static int same_grants(polyglue_list list) {
    return list.count == 2 && memcmp(list.items, expectedGrants, sizeof(expectedGrants)) == 0;
}

static void check_echo(polyglue_token choices) {
    nominal_lists_sharing grants[] = {expectedGrants[0], expectedGrants[1]};
    const polyglue_list grantList = {grants, 2};
    nominal_lists_selection input = {{expectedAvailabilities, 3}, &grantList};
    nominal_lists_selection selection;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_echo(choices, input, &selection, &owner, NULL) == POLYGLUE_OK);
    grants[0] = 4;
    CHECK(same_availabilities(selection.availabilities) && selection.grants != NULL && same_grants(*selection.grants));
    polyglue_value_clear(&owner);

    CHECK(nominal_lists_choices_echo(choices, input, &selection, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_value_is_empty(owner));
    input.grants = NULL;
    CHECK(nominal_lists_choices_echo(choices, input, &selection, &owner, NULL) == POLYGLUE_OK && selection.grants == NULL);
    polyglue_value_clear(&owner);
}

static void check_report(polyglue_token choices) {
    polyglue_result outcome;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_report(choices, (polyglue_list){NULL, 0}, &outcome, &owner, NULL) == POLYGLUE_OK);
    CHECK(outcome.failed == 0 && same_availabilities(*(const polyglue_list*)outcome.value));
    polyglue_value_clear(&owner);
    CHECK(nominal_lists_choices_report(choices, (polyglue_list){expectedGrants, 2}, &outcome, &owner, NULL) == POLYGLUE_OK);
    CHECK(outcome.failed == 1 && same_grants(*(const polyglue_list*)outcome.value));
    polyglue_value_clear(&owner);
}

static void check_confirm(polyglue_token choices, void (*finish)(void)) {
    nominal_lists_availability availabilities[] = {expectedAvailabilities[0], expectedAvailabilities[1], expectedAvailabilities[2]};
    const polyglue_list input = {availabilities, 3};
    polyglue_list result;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_confirm(choices, input, &operation, NULL) == POLYGLUE_OK);
    availabilities[0] = 0;

    if (finish != NULL) {
        finish();
    }

    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(same_availabilities(result));
    polyglue_value_clear(&owner);

    operation = (polyglue_token)POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_confirm(choices, input, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(operation));
}

static void check_invalid_results(polyglue_token choices, void (*finish)(void)) {
    const nominal_lists_sharing read = NOMINAL_LISTS_SHARING_READ;
    polyglue_result outcome;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_report(choices, (polyglue_list){&read, 1}, &outcome, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_value_is_empty(owner));

    polyglue_list result;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(nominal_lists_choices_confirm(choices, (polyglue_list){NULL, 0}, &operation, NULL) == POLYGLUE_OK);
    finish();
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_value_is_empty(owner) && polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
}

void check_c_choices(polyglue_token choices, void (*finish)(void)) {
    check_echo(choices);
    check_report(choices);
    check_confirm(choices, finish);

    if (finish != NULL) {
        check_invalid_results(choices, finish);
    }
}
