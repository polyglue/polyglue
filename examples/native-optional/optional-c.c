#include <polyglue/async.h>
#include <preferences/optional-selection.h>
#include <preferences/preferences.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct lookup_work {
    polyglue_completion completion;
    const polyglue_bytes_view* query;
    unsigned selections;
    int invalidResult;
} lookup_work;

static polyglue_status select_filter(void* cookie, preferences_search search, polyglue_reply* reply, polyglue_error_details** details) {
    lookup_work* work = cookie;
    ++work->selections;

    if (work->invalidResult) {
        static const uint8_t neither = 2;
        const preferences_selection invalid = {.enabled = &neither};
        const preferences_selection* result = &invalid;
        return polyglue_submit(reply, &result, sizeof(result), details);
    }

    return polyglue_submit(reply, &search.filter, sizeof(search.filter), details);
}

static polyglue_status lookup(void* cookie, const polyglue_bytes_view* query, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    lookup_work* work = cookie;
    work->completion = completion;
    work->query = query;
    return POLYGLUE_OK;
}

static polyglue_status probe(void* cookie, const int32_t* limit, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_result result = {0, &limit};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

/* A selection comes back as a success, and an absent one as a failure without a message. */
static polyglue_status select_optional(void* cookie, const preferences_selection* input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_bytes_view* message = NULL;
    const polyglue_result result = {input == NULL, input == NULL ? (const void*)&message : &input};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static int same_bytes(polyglue_bytes_view view, const uint8_t* bytes, size_t size) {
    return view.size == size && memcmp(view.data, bytes, size) == 0;
}

/* Every value of the selection is present and empty or zero. */
static void check_empty_values(const preferences_selection* selection) {
    CHECK(selection != NULL);
    CHECK(selection->enabled != NULL && *selection->enabled == 0);
    CHECK(selection->limit != NULL && *selection->limit == 0);
    CHECK(selection->label != NULL && selection->label->size == 0);
    CHECK(selection->attachment != NULL && selection->attachment->size == 0);
}

static void check_selection(polyglue_token preferences, lookup_work* work) {
    const polyglue_bytes_view empty = {NULL, 0};
    const int32_t limit = 0;
    uint8_t enabled = 0;
    preferences_selection selection = {&empty, &enabled, &limit, &empty};
    const preferences_search search = {&selection};
    const preferences_selection* result = NULL;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(preferences_select(preferences, search, &result, &owner, NULL) == POLYGLUE_OK);
    check_empty_values(result);

    // A call with an owner that still holds a result fails and leaves that result alone.
    const preferences_selection* held = result;
    CHECK(preferences_select(preferences, search, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(work->selections == 1);
    CHECK(result == held);
    check_empty_values(result);
    polyglue_value_clear(&owner);

    enabled = 2;
    CHECK(preferences_select(preferences, search, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    enabled = 0;
    const polyglue_bytes_view missing = {NULL, 2};
    selection.label = &missing;
    CHECK(preferences_select(preferences, search, &result, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(work->selections == 1 && polyglue_value_is_empty(owner));

    CHECK(preferences_select(preferences, (preferences_search){NULL}, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(result == NULL && work->selections == 2);
    polyglue_value_clear(&owner);

    work->invalidResult = 1;
    CHECK(preferences_select(preferences, (preferences_search){NULL}, &result, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_value_is_empty(owner));
}

static void check_lookup(polyglue_token preferences, lookup_work* work) {
    static const uint8_t original[] = {0xc3, 0xa9, 0};
    uint8_t text[] = {0xc3, 0xa9, 0};
    const polyglue_bytes_view input = {text, sizeof(text)};
    const polyglue_bytes_view* result = NULL;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(preferences_lookup(preferences, &input, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_NOT_READY);
    text[0] = 0xff;
    CHECK(work->query != NULL && same_bytes(*work->query, original, sizeof(original)));
    CHECK(polyglue_async_complete(work->completion, &work->query, sizeof(work->query), NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_end(work->completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK);
    CHECK(result != NULL && same_bytes(*result, original, sizeof(original)));
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token)POLYGLUE_TOKEN_INIT;
    CHECK(preferences_lookup(preferences, NULL, &operation, NULL) == POLYGLUE_OK && work->query == NULL);
    CHECK(polyglue_async_cancel(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_CANCELLED);
    CHECK(polyglue_value_is_empty(owner));
    CHECK(polyglue_async_complete(work->completion, &work->query, sizeof(work->query), NULL) == POLYGLUE_CANCELLED);
    CHECK(polyglue_async_end(work->completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
}

/* An absent value stays absent inside a result, in its success and in its error. */
static void check_results(polyglue_token preferences) {
    static const preferences_optional_selection_table table = {select_optional};
    const int32_t limit = 7;
    polyglue_result result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(preferences_probe(preferences, NULL, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(result.failed == 0 && *(const int32_t* const*)result.value == NULL);
    polyglue_value_clear(&owner);
    CHECK(preferences_probe(preferences, &limit, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(result.failed == 0 && **(const int32_t* const*)result.value == 7);
    polyglue_value_clear(&owner);

    const polyglue_bytes_view empty = {NULL, 0};
    const int32_t zero = 0;
    const uint8_t disabled = 0;
    const preferences_selection selection = {&empty, &disabled, &zero, &empty};
    polyglue_token selector = POLYGLUE_TOKEN_INIT;
    CHECK(preferences_optional_selection_implement(&table, NULL, NULL, NULL, &selector, NULL) == POLYGLUE_OK);
    CHECK(preferences_optional_selection_select(selector, &selection, &result, &owner, NULL) == POLYGLUE_OK && result.failed == 0);
    check_empty_values(*(const preferences_selection* const*)result.value);
    polyglue_value_clear(&owner);
    CHECK(preferences_optional_selection_select(selector, NULL, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(result.failed == 1 && *(const polyglue_bytes_view* const*)result.value == NULL);
    polyglue_value_clear(&owner);
    CHECK(polyglue_provider_release(selector, NULL) == POLYGLUE_OK);
}

int main(void) {
    static const preferences_table table = {select_filter, lookup, probe};
    lookup_work work = {0};
    polyglue_token preferences = POLYGLUE_TOKEN_INIT;
    CHECK(preferences_implement(&table, &work, NULL, NULL, &preferences, NULL) == POLYGLUE_OK);
    check_selection(preferences, &work);
    check_lookup(preferences, &work);
    check_results(preferences);
    CHECK(polyglue_provider_release(preferences, NULL) == POLYGLUE_OK);
    return EXIT_SUCCESS;
}
