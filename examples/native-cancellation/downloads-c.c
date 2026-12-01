#include <stdio.h>
#include <stdlib.h>

#include "polyglue-native.h"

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
    CHECK(polyglue_cancel_token_requested(cancellation, &requested) == POLYGLUE_OK && requested == 0);
    *result = size;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL download(void* cookie, polyglue_token completion, polyglue_token execution, int32_t size, polyglue_token cancellation) {
    uint8_t requested = 1;
    (void)cookie;
    ++entries;
    CHECK(polyglue_cancel_token_requested(cancellation, &requested) == POLYGLUE_OK && requested == 0);
    CHECK(polyglue_downloads_async_downloader_download_complete(completion, size) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK && polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* A C provider borrows the declared token, and the generated call rejects a cancelled or invalid token before entry. */
int main(void) {
    static const polyglue_downloads_interface_downloader_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_downloads_interface_downloader_table)}, probe, download};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_token source = {{0, 0}, 0, 0};
    polyglue_token token = {{0, 0}, 0, 0};
    polyglue_token operation = {{0, 0}, 0, 0};
    const polyglue_token invalid = {{0, 0}, 0, 0};
    int32_t result = 0;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_downloads_interface_downloader_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK && polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);

    CHECK(polyglue_downloads_call_downloader_probe(owner, 4, token, &result, NULL) == POLYGLUE_OK && result == 4);
    CHECK(polyglue_downloads_call_downloader_download(context, owner, 6, token, &operation) == POLYGLUE_OK);
    CHECK(polyglue_downloads_async_downloader_download_take(operation, &result) == POLYGLUE_OK && result == 6);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
    CHECK(polyglue_downloads_call_downloader_probe(owner, 4, invalid, &result, NULL) != POLYGLUE_OK && entries == 2);

    CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
    CHECK(polyglue_downloads_call_downloader_probe(owner, 4, token, &result, NULL) == POLYGLUE_CANCELLED);
    polyglue_token rejected = {{0, 0}, 0, 0};
    CHECK(polyglue_downloads_call_downloader_download(context, owner, 6, token, &rejected) == POLYGLUE_CANCELLED && entries == 2);

    CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK && polyglue_cancel_source_release(source) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C cancellation passed");
    return 0;
}
