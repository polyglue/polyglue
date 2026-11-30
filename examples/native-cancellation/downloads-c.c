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

static int entries = 0;

static pg_status PG_CALL probe(void *cookie, int32_t size, pg_token cancellation, int32_t *result) {
    uint8_t requested = 1;
    (void)cookie;
    ++entries;
    CHECK(pg_cancel_token_requested(cancellation, &requested) == PG_OK && requested == 0);
    *result = size;
    return PG_OK;
}

static pg_status PG_CALL download(void *cookie, pg_token completion, pg_token execution, int32_t size, pg_token cancellation) {
    uint8_t requested = 1;
    (void)cookie;
    ++entries;
    CHECK(pg_cancel_token_requested(cancellation, &requested) == PG_OK && requested == 0);
    CHECK(pg_downloads_async_downloader_download_complete(completion, size) == PG_OK);
    CHECK(pg_async_execution_end(execution) == PG_OK && pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
    return PG_OK;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

/* A C provider borrows the declared token, and the generated call rejects a cancelled or invalid token before entry. */
int main(void) {
    static const pg_downloads_interface_downloader_table table = {{PG_ABI_VERSION, sizeof(pg_downloads_interface_downloader_table)}, probe, download};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    pg_token source = {{0, 0}, 0, 0};
    pg_token token = {{0, 0}, 0, 0};
    pg_token operation = {{0, 0}, 0, 0};
    const pg_token invalid = {{0, 0}, 0, 0};
    int32_t result = 0;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_downloads_interface_downloader_bind(context, &table, NULL, destroy, &owner) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK && pg_cancel_source_token(source, &token) == PG_OK);

    CHECK(pg_downloads_call_downloader_probe(owner, 4, token, &result) == PG_OK && result == 4);
    CHECK(pg_downloads_call_downloader_download(context, owner, 6, token, &operation) == PG_OK);
    CHECK(pg_downloads_async_downloader_download_take(operation, &result) == PG_OK && result == 6);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_downloads_call_downloader_probe(owner, 4, invalid, &result) != PG_OK && entries == 2);

    CHECK(pg_cancel_source_request(source) == PG_OK);
    CHECK(pg_downloads_call_downloader_probe(owner, 4, token, &result) == PG_CANCELLED);
    pg_token rejected = {{0, 0}, 0, 0};
    CHECK(pg_downloads_call_downloader_download(context, owner, 6, token, &rejected) == PG_CANCELLED && entries == 2);

    CHECK(pg_cancel_token_release(token) == PG_OK && pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C cancellation passed");
    return 0;
}
