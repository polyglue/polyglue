#include <stdio.h>
#include <stdlib.h>

#include "downloads.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int entries = 0;

static polyglue_status POLYGLUE_CALL probe(void* cookie, int32_t size, polyglue_token cancellation, int32_t* result, polyglue_error_details** details) {
    (void)details;

    uint8_t requested = 1;
    (void)cookie;
    ++entries;
    CHECK(polyglue_cancel_token_requested(cancellation, &requested, NULL) == POLYGLUE_OK && requested == 0);
    *result = size;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL download(void* cookie, polyglue_token completion, polyglue_token execution, int32_t size, polyglue_token cancellation) {
    uint8_t requested = 1;
    (void)cookie;
    ++entries;
    CHECK(polyglue_cancel_token_requested(cancellation, &requested, NULL) == POLYGLUE_OK && requested == 0);
    CHECK(downloads_downloader_download_complete(completion, size) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution, NULL) == POLYGLUE_OK && polyglue_async_execution_release(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* A C provider borrows the declared token, and the generated call rejects a cancelled or invalid token before entry. */
int main(void) {
    static const downloads_downloader_table table = {{POLYGLUE_ABI_VERSION, sizeof(downloads_downloader_table)}, probe, download};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token token = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    const polyglue_token invalid = POLYGLUE_TOKEN_INIT;
    int32_t result = 0;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(downloads_downloader_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_create(context, &source, NULL) == POLYGLUE_OK && polyglue_cancel_source_token(source, &token, NULL) == POLYGLUE_OK);

    CHECK(downloads_downloader_probe(owner, 4, token, &result, NULL) == POLYGLUE_OK && result == 4);
    CHECK(downloads_downloader_download(context, owner, 6, token, &operation) == POLYGLUE_OK);
    CHECK(downloads_downloader_download_take(operation, &result, NULL) == POLYGLUE_OK && result == 6);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(downloads_downloader_probe(owner, 4, invalid, &result, NULL) != POLYGLUE_OK && entries == 2);

    CHECK(polyglue_cancel_source_request(source, NULL) == POLYGLUE_OK);
    CHECK(downloads_downloader_probe(owner, 4, token, &result, NULL) == POLYGLUE_CANCELLED);
    polyglue_token rejected = POLYGLUE_TOKEN_INIT;
    CHECK(downloads_downloader_download(context, owner, 6, token, &rejected) == POLYGLUE_CANCELLED && entries == 2);

    CHECK(polyglue_cancel_token_release(token, NULL) == POLYGLUE_OK && polyglue_cancel_source_release(source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C cancellation passed");
    return 0;
}
