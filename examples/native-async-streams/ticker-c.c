#include "ticker.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token context = POLYGLUE_TOKEN_INIT;

/* The provider ends each stream at once and moves its source into the completion. */
static polyglue_status POLYGLUE_CALL quotes(void *cookie, polyglue_token completion, polyglue_token execution, int32_t count) {
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    (void)cookie;
    (void)count;
    CHECK(polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK, NULL) == POLYGLUE_OK && polyglue_stream_release(producer, NULL) == POLYGLUE_OK);
    CHECK(ticker_ticker_quotes_complete(completion, source) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution, NULL) == POLYGLUE_OK && polyglue_async_execution_release(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const ticker_ticker_table table = {{POLYGLUE_ABI_VERSION, sizeof(ticker_ticker_table)}, quotes};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    ticker_stream_quote_event event;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(ticker_ticker_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    CHECK(ticker_ticker_quotes(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(ticker_ticker_quotes_take(operation, &source, NULL) == POLYGLUE_OK && !polyglue_provider_is_empty(source));
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    operation = empty;
    CHECK(polyglue_stream_subscribe(source, &subscription, NULL) == POLYGLUE_OK);
    CHECK(ticker_stream_quote_take(subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
    ticker_stream_quote_event_clear(&event);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&source);

    /* An operation released before its result is taken releases the stream source with the payload. */
    CHECK(ticker_ticker_quotes(context, owner, 1, &operation) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C async streams passed");
    return 0;
}
