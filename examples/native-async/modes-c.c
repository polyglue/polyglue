#include <stdio.h>

#include "async-example.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status POLYGLUE_CALL choose(void* cookie, int16_t count, async_example_selection input, async_example_selection* result, polyglue_error_details** details) {
    (void)details;

    unsigned* calls = cookie;
    ++*calls;
    *result = input;

    if (count < 0) {
        result->choice.mode = 0;
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL update(void* cookie, polyglue_token completion, polyglue_token execution, async_example_mode mode, async_example_access access) {
    unsigned* calls = cookie;
    ++*calls;

    if (mode == ASYNC_EXAMPLE_MODE_DEFAULT) {
        CHECK(async_example_mode_selector_update_complete(completion, 2) == POLYGLUE_INVALID_DESCRIPTOR);
    } else {
        CHECK(async_example_mode_selector_update_complete(completion, access) == POLYGLUE_OK);
    }

    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const async_example_mode_selector_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, choose, update};
    unsigned calls = 0;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(async_example_mode_selector_bind(context, &table, &calls, destroy, &owner) == POLYGLUE_OK);
    const async_example_selection input = {{ASYNC_EXAMPLE_MODE_DEFAULT, ASYNC_EXAMPLE_ACCESS_COMBINED}};
    async_example_selection result = {0};
    CHECK(async_example_mode_selector_choose(owner, 1, input, &result, NULL) == POLYGLUE_OK);
    CHECK(result.choice.mode == INT32_MIN && result.choice.access == UINT32_C(2147483649));

    async_example_selection invalid = input;
    invalid.choice.access |= 2;
    CHECK(async_example_mode_selector_choose(owner, 2, invalid, &result, NULL) == POLYGLUE_INVALID_ARGUMENT && calls == 1);
    CHECK(async_example_mode_selector_choose(owner, -1, input, &result, NULL) == POLYGLUE_INVALID_DESCRIPTOR && calls == 2);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_mode_selector_update(context, owner, 99, 0, &operation) == POLYGLUE_INVALID_ARGUMENT && !operation.ticket && calls == 2);
    CHECK(async_example_mode_selector_update(context, owner, ASYNC_EXAMPLE_MODE_CURRENT, 0, &operation) == POLYGLUE_OK);
    async_example_access access = ASYNC_EXAMPLE_ACCESS_REMOTE;
    CHECK(async_example_mode_selector_update_take(operation, &access) == POLYGLUE_OK && access == 0);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_mode_selector_update(context, owner, ASYNC_EXAMPLE_MODE_DEFAULT, ASYNC_EXAMPLE_ACCESS_REMOTE, &operation) == POLYGLUE_OK);
    CHECK(async_example_mode_selector_update_take(operation, &access) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    return 0;
}
