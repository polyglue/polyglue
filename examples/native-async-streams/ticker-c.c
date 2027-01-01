#include <polyglue/async.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ticker/quote.h>
#include <ticker/ticker.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

/* The producer of the last stream, which sends its quotes after the call ended. */
typedef struct Feed {
    polyglue_token producer;
} Feed;

/* The source moves into the completion, so the ticker releases only its producer. */
static polyglue_status quotes(void* cookie, int32_t count, polyglue_completion completion, polyglue_error_details** details) {
    (void)count;
    Feed* feed = cookie;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &feed->producer, &source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_complete(completion, &source, sizeof(source), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

static void end_feed(Feed* feed) {
    CHECK(polyglue_stream_end(feed->producer, POLYGLUE_OK, NULL) == POLYGLUE_OK);
    polyglue_stream_clear(&feed->producer);
}

int main(void) {
    static const ticker_table table = {quotes};
    static const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    Feed feed = {POLYGLUE_TOKEN_INIT};
    polyglue_token ticker = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    ticker_quote quote = {{NULL, 0}, 0};
    uint8_t present = 0;
    CHECK(ticker_implement(&table, &feed, NULL, NULL, &ticker, NULL) == POLYGLUE_OK);

    CHECK(ticker_quotes(ticker, 1, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &source, sizeof(source), NULL, NULL) == POLYGLUE_OK && !polyglue_provider_is_empty(source));
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    operation = empty;
    CHECK(polyglue_stream_subscribe(source, &subscription, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_request(subscription, 1, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_take(subscription, &present, &quote, sizeof(quote), &owner, NULL) == POLYGLUE_NOT_READY);

    const ticker_quote sent = {polyglue_text("PGL"), 250};
    CHECK(polyglue_stream_offer(feed.producer, &sent, sizeof(sent), NULL) == POLYGLUE_OK);
    end_feed(&feed);
    CHECK(polyglue_stream_take(subscription, &present, &quote, sizeof(quote), &owner, NULL) == POLYGLUE_OK && present == 1);
    CHECK(quote.symbol.size == 3 && memcmp(quote.symbol.data, "PGL", 3) == 0 && quote.price == 250);
    polyglue_value_clear(&owner);
    CHECK(polyglue_stream_take(subscription, &present, &quote, sizeof(quote), &owner, NULL) == POLYGLUE_OK && present == 0);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&source);

    /* An operation released before its result is taken releases the stream source with the result, so the producer finds no reader. */
    CHECK(ticker_quotes(ticker, 1, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_offer(feed.producer, &sent, sizeof(sent), NULL) == POLYGLUE_CANCELLED);
    polyglue_stream_clear(&feed.producer);

    CHECK(polyglue_provider_release(ticker, NULL) == POLYGLUE_OK);
    puts("C async streams passed");
    return 0;
}
