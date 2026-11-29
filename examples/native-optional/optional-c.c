#include <stdio.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); abort(); } } while (0)

typedef struct lookup_work {
    pg_token completion;
    pg_token execution;
    pg_preferences_optional_string query;
    unsigned selections;
    int invalid_result;
} lookup_work;

static pg_status PG_CALL select_filter(void *cookie, pg_preferences_value_search search, polyglue_submit_pg_preferences_call_preferences_select submit, void *result) {
    lookup_work *work = cookie;
    ++work->selections;

    if (work->invalid_result) {
        search.filter.present = 2;
    }

    return submit(result, search.filter);
}

static pg_status PG_CALL lookup(void *cookie, pg_token completion, pg_token execution, pg_preferences_optional_string query) {
    lookup_work *work = cookie;
    work->completion = completion;
    work->execution = execution;
    work->query = query;
    return PG_OK;
}

static pg_status PG_CALL probe(void *cookie, pg_preferences_optional_int32 limit, polyglue_submit_pg_preferences_call_preferences_probe submit, void *result) {
    (void)cookie;
    return submit(result, pg_preferences_result_14_optional_int32_optional_string_success(limit));
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

static pg_status PG_CALL compare_bytes(void *cookie, pg_bytes_view value) {
    const pg_bytes_view *expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(value.size == 0 || memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return PG_OK;
}

static void verify_selection(pg_token owner, lookup_work *work) {
    const pg_bytes_view empty = {0};
    const pg_preferences_value_selection selection = {
        pg_preferences_optional_string_some(empty),
        pg_preferences_optional_bool_some(0),
        pg_preferences_optional_int32_some(0),
        pg_preferences_optional_bytes_some(empty),
    };
    pg_preferences_value_search search = {pg_preferences_optional_value_selection_some(selection)};
    polyglue_owned_pg_preferences_optional_value_selection result = {0};

    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_OK);
    CHECK(result.initialized == 1 && result.present == 1);
    CHECK(result.value.enabled.initialized == 1 && result.value.enabled.present == 1 && result.value.enabled.value == 0);
    CHECK(result.value.limit.initialized == 1 && result.value.limit.present == 1 && result.value.limit.value == 0);
    CHECK(result.value.label.initialized == 1 && result.value.label.present == 1);
    pg_bytes_view expected = {0};
    CHECK(pg_value_read(result.value.label.value, PG_VALUE_UTF8, compare_bytes, &expected) == PG_OK);
    CHECK(result.value.attachment.initialized == 1 && result.value.attachment.present == 1);
    CHECK(pg_value_read(result.value.attachment.value, PG_VALUE_BYTES, compare_bytes, &expected) == PG_OK);
    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_INVALID_ARGUMENT);
    polyglue_owned_pg_preferences_optional_value_selection_clear(&result);
    CHECK(result.initialized == 0);

    search.filter.value.enabled.present = 2;
    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_INVALID_ARGUMENT);
    search.filter.value.enabled.present = 1;
    search.filter.value.enabled.value = 2;
    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_INVALID_ARGUMENT);
    CHECK(work->selections == 1);

    search.filter.present = 0;
    search.filter.value.label.value = (pg_bytes_view){NULL, 2};
    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_OK);
    CHECK(result.initialized == 1 && result.present == 0 && work->selections == 2);
    polyglue_owned_pg_preferences_optional_value_selection_clear(&result);

    work->invalid_result = 1;
    CHECK(pg_preferences_call_preferences_select(owner, search, &result) == PG_INVALID_DESCRIPTOR);
    CHECK(result.initialized == 0);
}

static void verify_lookup(pg_token context, pg_token owner, lookup_work *work) {
    uint8_t text[] = {0xc3, 0xa9, 0};
    uint8_t original[] = {0xc3, 0xa9, 0};
    const pg_bytes_view input = {text, sizeof(text)};
    pg_bytes_view expected = {original, sizeof(original)};
    pg_token operation = {0};
    polyglue_owned_pg_preferences_optional_string result = {0};
    CHECK(pg_preferences_call_preferences_lookup(context, owner, pg_preferences_optional_string_some(input), &operation) == PG_OK);
    CHECK(pg_preferences_async_preferences_lookup_take(operation, &result) == PG_NOT_READY);
    text[0] = 0xff;
    CHECK(work->query.present == 1 && work->query.value.data[0] == original[0]);
    CHECK(pg_preferences_async_preferences_lookup_complete(work->completion, work->query) == PG_OK);
    CHECK(pg_async_execution_end(work->execution) == PG_OK);
    CHECK(pg_async_execution_release(work->execution) == PG_OK);
    CHECK(pg_async_completion_release(work->completion) == PG_OK);
    CHECK(pg_preferences_async_preferences_lookup_take(operation, &result) == PG_OK);
    CHECK(result.initialized == 1 && result.present == 1);
    CHECK(pg_value_read(result.value, PG_VALUE_UTF8, compare_bytes, &expected) == PG_OK);
    polyglue_owned_pg_preferences_optional_string_clear(&result);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_preferences_call_preferences_lookup(context, owner, pg_preferences_optional_string_none(), &operation) == PG_OK);
    CHECK(pg_async_cancel(operation) == PG_OK);
    CHECK(pg_preferences_async_preferences_lookup_take(operation, &result) == PG_CANCELLED);
    CHECK(result.initialized == 0);
    CHECK(pg_preferences_async_preferences_lookup_complete(work->completion, work->query) == PG_CANCELLED);
    CHECK(pg_async_execution_end(work->execution) == PG_OK);
    CHECK(pg_async_execution_release(work->execution) == PG_OK);
    CHECK(pg_async_completion_release(work->completion) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);
}

int main(void) {
    const pg_preferences_interface_preferences_table table = {{PG_ABI_VERSION, sizeof(table)}, select_filter, lookup, probe};
    lookup_work work = {0};
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_preferences_interface_preferences_bind(context, &table, &work, destroy, &owner) == PG_OK);
    verify_selection(owner, &work);
    verify_lookup(context, owner, &work);
    polyglue_owned_pg_preferences_result_14_optional_int32_optional_string result = {0};
    CHECK(pg_preferences_call_preferences_probe(owner, pg_preferences_optional_int32_none(), &result) == PG_OK);
    CHECK(result.initialized == 1 && result.tag == 0 && result.payload.success.initialized == 1 && result.payload.success.present == 0);
    polyglue_owned_pg_preferences_result_14_optional_int32_optional_string_clear(&result);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}
