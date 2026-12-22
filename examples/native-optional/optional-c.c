#include <stdio.h>
#include <string.h>

#include "preferences.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct lookup_work {
    polyglue_token completion;
    polyglue_token execution;
    preferences_optional_string query;
    unsigned selections;
    int invalidResult;
} lookup_work;

static polyglue_status POLYGLUE_CALL select_filter(void* cookie, preferences_search search, preferences_preferences_select_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    lookup_work* work = cookie;
    ++work->selections;

    if (work->invalidResult) {
        search.filter.present = 2;
    }

    return submit(result, search.filter);
}

static polyglue_status POLYGLUE_CALL lookup(void* cookie, polyglue_token completion, polyglue_token execution, preferences_optional_string query) {
    lookup_work* work = cookie;
    work->completion = completion;
    work->execution = execution;
    work->query = query;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL probe(void* cookie, preferences_optional_int32 limit, preferences_preferences_probe_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, preferences_result_14_optional_int32_optional_string_success(limit));
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL compare_bytes(void* cookie, polyglue_bytes_view value) {
    const polyglue_bytes_view* expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(value.size == 0 || memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return POLYGLUE_OK;
}

static void verify_selection(polyglue_token owner, lookup_work* work) {
    const polyglue_bytes_view empty = {0};
    const preferences_selection selection = {
        preferences_optional_string_some(empty),
        preferences_optional_bool_some(0),
        preferences_optional_int32_some(0),
        preferences_optional_bytes_some(empty),
    };
    preferences_search search = {preferences_optional_selection_some(selection)};
    preferences_optional_selection_owned result = {0};

    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.present == 1);
    CHECK(result.value.enabled.initialized == 1 && result.value.enabled.present == 1 && result.value.enabled.value == 0);
    CHECK(result.value.limit.initialized == 1 && result.value.limit.present == 1 && result.value.limit.value == 0);
    CHECK(result.value.label.initialized == 1 && result.value.label.present == 1);
    polyglue_bytes_view expected = {0};
    CHECK(polyglue_value_read(result.value.label.value, POLYGLUE_VALUE_UTF8, compare_bytes, &expected, NULL) == POLYGLUE_OK);
    CHECK(result.value.attachment.initialized == 1 && result.value.attachment.present == 1);
    CHECK(polyglue_value_read(result.value.attachment.value, POLYGLUE_VALUE_BYTES, compare_bytes, &expected, NULL) == POLYGLUE_OK);
    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    preferences_optional_selection_owned_clear(&result);
    CHECK(result.initialized == 0);

    search.filter.value.enabled.present = 2;
    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    search.filter.value.enabled.present = 1;
    search.filter.value.enabled.value = 2;
    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(work->selections == 1);

    search.filter.present = 0;
    search.filter.value.label.value = (polyglue_bytes_view){NULL, 2};
    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.present == 0 && work->selections == 2);
    preferences_optional_selection_owned_clear(&result);

    work->invalidResult = 1;
    CHECK(preferences_preferences_select(owner, search, &result, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(result.initialized == 0);
}

static void verify_lookup(polyglue_token context, polyglue_token owner, lookup_work* work) {
    uint8_t text[] = {0xc3, 0xa9, 0};
    uint8_t original[] = {0xc3, 0xa9, 0};
    const polyglue_bytes_view input = {text, sizeof(text)};
    polyglue_bytes_view expected = {original, sizeof(original)};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    preferences_optional_string_owned result = {0};
    CHECK(preferences_preferences_lookup(context, owner, preferences_optional_string_some(input), &operation) == POLYGLUE_OK);
    CHECK(preferences_preferences_lookup_take(operation, &result, NULL) == POLYGLUE_NOT_READY);
    text[0] = 0xff;
    CHECK(work->query.present == 1 && work->query.value.data[0] == original[0]);
    CHECK(preferences_preferences_lookup_complete(work->completion, work->query) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(work->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(work->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(work->completion, NULL) == POLYGLUE_OK);
    CHECK(preferences_preferences_lookup_take(operation, &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.present == 1);
    CHECK(polyglue_value_read(result.value, POLYGLUE_VALUE_UTF8, compare_bytes, &expected, NULL) == POLYGLUE_OK);
    preferences_optional_string_owned_clear(&result);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(preferences_preferences_lookup(context, owner, preferences_optional_string_none(), &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_cancel(operation, NULL) == POLYGLUE_OK);
    CHECK(preferences_preferences_lookup_take(operation, &result, NULL) == POLYGLUE_CANCELLED);
    CHECK(result.initialized == 0);
    CHECK(preferences_preferences_lookup_complete(work->completion, work->query) == POLYGLUE_CANCELLED);
    CHECK(polyglue_async_execution_end(work->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(work->execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(work->completion, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
}

int main(void) {
    const preferences_preferences_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, select_filter, lookup, probe};
    lookup_work work = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(preferences_preferences_bind(context, &table, &work, destroy, &owner) == POLYGLUE_OK);
    verify_selection(owner, &work);
    verify_lookup(context, owner, &work);
    preferences_result_14_optional_int32_optional_string_owned result = {0};
    CHECK(preferences_preferences_probe(owner, preferences_optional_int32_none(), &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.tag == 0 && result.payload.success.initialized == 1 && result.payload.success.present == 0);
    preferences_result_14_optional_int32_optional_string_owned_clear(&result);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}
