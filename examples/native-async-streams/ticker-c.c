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

static pg_token context = {{0, 0}, 0, 0};

/* The provider ends each stream at once and moves its source into the completion. */
static pg_status PG_CALL quotes(void *cookie, pg_token completion, pg_token execution, int32_t count) {
    pg_token producer = {{0, 0}, 0, 0};
    pg_token source = {{0, 0}, 0, 0};
    (void)cookie;
    (void)count;
    CHECK(pg_stream_create(context, PG_STREAM_DEFAULT_CAPACITY, &producer, &source) == PG_OK);
    CHECK(pg_stream_end(producer, PG_OK) == PG_OK && pg_stream_release(producer) == PG_OK);
    CHECK(pg_ticker_async_ticker_quotes_complete(completion, source) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK && pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const pg_ticker_interface_ticker_table table = {{PG_ABI_VERSION, sizeof(pg_ticker_interface_ticker_table)}, quotes};
    pg_token owner = {{0, 0}, 0, 0};
    pg_token operation = {{0, 0}, 0, 0};
    pg_token source = {{0, 0}, 0, 0};
    pg_token subscription = {{0, 0}, 0, 0};
    const pg_token empty = {{0, 0}, 0, 0};
    pg_ticker_stream_value_quote_event event;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_ticker_interface_ticker_bind(context, &table, NULL, destroy, &owner) == PG_OK);

    CHECK(pg_ticker_call_ticker_quotes(context, owner, 1, &operation) == PG_OK);
    CHECK(pg_ticker_async_ticker_quotes_take(operation, &source) == PG_OK && !pg_provider_is_empty(source));
    CHECK(pg_async_operation_release(operation) == PG_OK);
    operation = empty;
    CHECK(pg_stream_subscribe(source, &subscription) == PG_OK);
    CHECK(pg_ticker_stream_value_quote_take(subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_OK);
    pg_ticker_stream_value_quote_event_clear(&event);
    pg_stream_clear(&subscription);
    pg_stream_clear(&source);

    /* An operation released before its result is taken releases the stream source with the payload. */
    CHECK(pg_ticker_call_ticker_quotes(context, owner, 1, &operation) == PG_OK);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C async streams passed");
    return 0;
}
