#include <async-example/availability-selector.h>
#include <async-example/selection.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status choose(void* cookie, int16_t count, async_example_selection input, polyglue_reply* reply, polyglue_error_details** details) {
    unsigned* calls = cookie;
    ++*calls;

    if (count < 0) {
        input.choice.availability = 0;
    }

    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status update(void* cookie, async_example_availability availability, async_example_sharing sharing, polyglue_completion completion, polyglue_error_details** details) {
    unsigned* calls = cookie;
    ++*calls;
    const async_example_sharing result = availability == ASYNC_EXAMPLE_AVAILABILITY_DEFAULT ? 2 : sharing;
    CHECK(polyglue_async_complete(completion, &result, sizeof(result), NULL) == (result == 2 ? POLYGLUE_INVALID_DESCRIPTOR : POLYGLUE_OK));
    return polyglue_async_end(completion, details);
}

int main(void) {
    static const async_example_availability_selector_table table = {choose, update};
    unsigned calls = 0;
    polyglue_token selector = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_availability_selector_implement(&table, &calls, NULL, NULL, &selector, NULL) == POLYGLUE_OK);
    const async_example_selection input = {{ASYNC_EXAMPLE_AVAILABILITY_DEFAULT, ASYNC_EXAMPLE_SHARING_COMBINED}};
    async_example_selection result = {0};
    CHECK(async_example_availability_selector_choose(selector, 1, input, &result, NULL) == POLYGLUE_OK);
    CHECK(result.choice.availability == INT32_MIN && result.choice.sharing == UINT32_C(2147483649));

    async_example_selection invalid = input;
    invalid.choice.sharing |= 2;
    CHECK(async_example_availability_selector_choose(selector, 2, invalid, &result, NULL) == POLYGLUE_INVALID_ARGUMENT && calls == 1);
    CHECK(async_example_availability_selector_choose(selector, -1, input, &result, NULL) == POLYGLUE_INVALID_DESCRIPTOR && calls == 2);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(async_example_availability_selector_update(selector, 99, 0, &operation, NULL) == POLYGLUE_INVALID_ARGUMENT && !operation.ticket && calls == 2);
    CHECK(async_example_availability_selector_update(selector, ASYNC_EXAMPLE_AVAILABILITY_CURRENT, 0, &operation, NULL) == POLYGLUE_OK);
    async_example_sharing sharing = ASYNC_EXAMPLE_SHARING_REMOTE;
    CHECK(polyglue_async_take(operation, &sharing, sizeof(sharing), NULL, NULL) == POLYGLUE_OK && sharing == 0);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(async_example_availability_selector_update(selector, ASYNC_EXAMPLE_AVAILABILITY_DEFAULT, ASYNC_EXAMPLE_SHARING_REMOTE, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &sharing, sizeof(sharing), NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(selector, NULL) == POLYGLUE_OK);
    return 0;
}
