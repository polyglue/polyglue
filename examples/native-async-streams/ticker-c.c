#include "polyglue-native.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token context = {{0, 0}, 0, 0};

/* The provider ends each stream at once and moves its source into the completion. */
static polyglue_status POLYGLUE_CALL quotes(void *cookie, polyglue_token completion, polyglue_token execution, int32_t count) {
    polyglue_token producer = {{0, 0}, 0, 0};
    polyglue_token source = {{0, 0}, 0, 0};
    (void)cookie;
    (void)count;
    CHECK(polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source) == POLYGLUE_OK);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK) == POLYGLUE_OK && polyglue_stream_release(producer) == POLYGLUE_OK);
    CHECK(polyglue_ticker_async_ticker_quotes_complete(completion, source) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK && polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const polyglue_ticker_interface_ticker_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_ticker_interface_ticker_table)}, quotes};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_token operation = {{0, 0}, 0, 0};
    polyglue_token source = {{0, 0}, 0, 0};
    polyglue_token subscription = {{0, 0}, 0, 0};
    const polyglue_token empty = {{0, 0}, 0, 0};
    polyglue_ticker_stream_value_quote_event event;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_ticker_interface_ticker_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    CHECK(polyglue_ticker_call_ticker_quotes(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(polyglue_ticker_async_ticker_quotes_take(operation, &source) == POLYGLUE_OK && !polyglue_provider_is_empty(source));
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    operation = empty;
    CHECK(polyglue_stream_subscribe(source, &subscription) == POLYGLUE_OK);
    CHECK(polyglue_ticker_stream_value_quote_take(subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
    polyglue_ticker_stream_value_quote_event_clear(&event);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&source);

    /* An operation released before its result is taken releases the stream source with the payload. */
    CHECK(polyglue_ticker_call_ticker_quotes(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C async streams passed");
    return 0;
}
