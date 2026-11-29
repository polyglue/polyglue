#include <stdio.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static pg_status PG_CALL choose(void* cookie, int16_t count, pg_async_example_value_selection input, pg_async_example_value_selection* result) {
    unsigned* calls = cookie;
    ++*calls;
    *result = input;

    if (count < 0) {
        result->choice.mode = 0;
    }

    return PG_OK;
}

static pg_status PG_CALL update(void* cookie, pg_token completion, pg_token execution, pg_async_example_enum_mode mode, pg_async_example_flags_access access) {
    unsigned* calls = cookie;
    ++*calls;

    if (mode == PG_ASYNC_EXAMPLE_ENUM_MODE_DEFAULT) {
        CHECK(pg_async_example_async_mode_selector_update_complete(completion, 2) == PG_INVALID_DESCRIPTOR);
    } else {
        CHECK(pg_async_example_async_mode_selector_update_complete(completion, access) == PG_OK);
    }

    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const pg_async_example_interface_mode_selector_table table = {{PG_ABI_VERSION, sizeof(table)}, choose, update};
    unsigned calls = 0;
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_async_example_interface_mode_selector_bind(context, &table, &calls, destroy, &owner) == PG_OK);
    const pg_async_example_value_selection input = {{PG_ASYNC_EXAMPLE_ENUM_MODE_DEFAULT, PG_ASYNC_EXAMPLE_FLAGS_ACCESS_COMBINED}};
    pg_async_example_value_selection result = {0};
    CHECK(pg_async_example_call_mode_selector_choose(owner, 1, input, &result) == PG_OK);
    CHECK(result.choice.mode == INT32_MIN && result.choice.access == UINT32_C(2147483649));

    pg_async_example_value_selection invalid = input;
    invalid.choice.access |= 2;
    CHECK(pg_async_example_call_mode_selector_choose(owner, 2, invalid, &result) == PG_INVALID_ARGUMENT && calls == 1);
    CHECK(pg_async_example_call_mode_selector_choose(owner, -1, input, &result) == PG_INVALID_DESCRIPTOR && calls == 2);

    pg_token operation = {0};
    CHECK(pg_async_example_call_mode_selector_update(context, owner, 99, 0, &operation) == PG_INVALID_ARGUMENT && !operation.ticket && calls == 2);
    CHECK(pg_async_example_call_mode_selector_update(context, owner, PG_ASYNC_EXAMPLE_ENUM_MODE_CURRENT, 0, &operation) == PG_OK);
    pg_async_example_flags_access access = PG_ASYNC_EXAMPLE_FLAGS_ACCESS_REMOTE;
    CHECK(pg_async_example_async_mode_selector_update_take(operation, &access) == PG_OK && access == 0);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_async_example_call_mode_selector_update(context, owner, PG_ASYNC_EXAMPLE_ENUM_MODE_DEFAULT, PG_ASYNC_EXAMPLE_FLAGS_ACCESS_REMOTE, &operation) == PG_OK);
    CHECK(pg_async_example_async_mode_selector_update_take(operation, &access) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    return 0;
}
