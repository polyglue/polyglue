#include <stdio.h>
#include <stdlib.h>

#include "archive.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_token stored = POLYGLUE_TOKEN_INIT;

static polyglue_status POLYGLUE_CALL find(void* cookie, polyglue_bytes_view name, archive_archive_find_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? archive_optional_data_ref_some(stored) : archive_optional_data_ref_none());
}

static polyglue_status POLYGLUE_CALL load(void* cookie, polyglue_bytes_view name, archive_archive_load_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? archive_result_8_data_ref_failure_success(stored) : archive_result_8_data_ref_failure_failure(ARCHIVE_FAILURE_MISSING));
}

static polyglue_status POLYGLUE_CALL all(void* cookie, archive_archive_all_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_token items[3] = {stored, stored, stored};
    const archive_list_data_ref list = {items, 3};
    (void)cookie;
    return submit(resultCookie, list);
}

static polyglue_status POLYGLUE_CALL total(void* cookie, archive_list_data_ref chunks, uint64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 0;

    for (uint64_t index = 0; index < chunks.count; ++index) {
        uint64_t size = 0;
        CHECK(polyglue_data_size(chunks.items[index], &size, NULL) == POLYGLUE_OK);
        *result += size;
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, archive_optional_page page, archive_archive_echo_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, page);
}

static polyglue_status POLYGLUE_CALL shelve(void* cookie, archive_shelf shelf, archive_archive_shelve_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, shelf);
}

static void finish(polyglue_token completion, polyglue_token execution) {
    CHECK(polyglue_async_execution_end(execution, NULL) == POLYGLUE_OK && polyglue_async_execution_release(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion, NULL) == POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL fetch(void* cookie, polyglue_token completion, polyglue_token execution, int32_t size) {
    (void)cookie;
    (void)size;
    CHECK(archive_loader_fetch_complete(completion, stored) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL measure(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token data, polyglue_token extra) {
    uint64_t first = 0;
    uint64_t second = 0;
    (void)cookie;
    CHECK(polyglue_data_size(data, &first, NULL) == POLYGLUE_OK && polyglue_data_size(extra, &second, NULL) == POLYGLUE_OK);
    CHECK(archive_loader_measure_complete(completion, first + second) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static polyglue_token keepCompletion = POLYGLUE_TOKEN_INIT;
static polyglue_token keepExecution = POLYGLUE_TOKEN_INIT;
static archive_page keptPage;

/* The loader answers later, so the page it was given must keep its DataRef owners after the caller released them. */
static polyglue_status POLYGLUE_CALL keep(void* cookie, polyglue_token completion, polyglue_token execution, archive_page page) {
    (void)cookie;
    keepCompletion = completion;
    keepExecution = execution;
    keptPage = page;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL stack(void* cookie, polyglue_token completion, polyglue_token execution, archive_list_shelf shelves) {
    archive_optional_shelf top = {0, {ARCHIVE_SHELF_EMPTY, {POLYGLUE_TOKEN_INIT}}};
    (void)cookie;

    if (shelves.count > 0) {
        top.present = 1;
        top.value = shelves.items[shelves.count - 1];
    }

    CHECK(archive_loader_stack_complete(completion, top) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* Each returned wrapper retains its DataRef owners, and its clear function releases them without copying the bytes. */
int main(void) {
    static const archive_archive_table table = {{POLYGLUE_ABI_VERSION, sizeof(archive_archive_table)}, find, load, all, total, echo, shelve};
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_bytes_view cover = {(const uint8_t*)"cover", 5};
    const polyglue_bytes_view other = {(const uint8_t*)"x", 1};
    const polyglue_bytes_view source = {bytes, 4};
    uint64_t before = 0;
    uint64_t after = 0;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_copy(context, source, &stored, NULL) == POLYGLUE_OK);
    CHECK(archive_archive_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    polyglue_data_copy_count(&before, NULL);

    archive_optional_data_ref_owned found = {0, 0, POLYGLUE_TOKEN_INIT};
    CHECK(archive_archive_find(owner, cover, &found, NULL) == POLYGLUE_OK && found.present == 1);
    archive_optional_data_ref_owned_clear(&found);
    CHECK(archive_archive_find(owner, other, &found, NULL) == POLYGLUE_OK && found.present == 0);
    archive_optional_data_ref_owned_clear(&found);

    archive_result_8_data_ref_failure_owned loaded = {0, 0, {POLYGLUE_TOKEN_INIT}};
    CHECK(archive_archive_load(owner, cover, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 0);
    archive_result_8_data_ref_failure_owned_clear(&loaded);

    archive_list_data_ref_owned listed = {NULL, 0};
    CHECK(archive_archive_all(owner, &listed, NULL) == POLYGLUE_OK && listed.count == 3);
    const archive_list_data_ref view = {listed.items, listed.count};
    uint64_t size = 0;
    CHECK(archive_archive_total(owner, view, &size, NULL) == POLYGLUE_OK && size == 12);
    archive_list_data_ref_owned_clear(&listed);

    /* A variant case that holds a DataRef retains it in the returned shelf, and its clear function releases it. */
    archive_shelf coverShelf = {ARCHIVE_SHELF_COVER, {POLYGLUE_TOKEN_INIT}};
    coverShelf.payload.cover = stored;
    archive_shelf_owned shelved = {0, 0, {POLYGLUE_TOKEN_INIT}};
    uint64_t shelvedSize = 0;
    CHECK(archive_archive_shelve(owner, coverShelf, &shelved, NULL) == POLYGLUE_OK && shelved.tag == ARCHIVE_SHELF_COVER && polyglue_data_size(shelved.payload.cover, &shelvedSize, NULL) == POLYGLUE_OK && shelvedSize == 4);
    archive_shelf_owned_clear(&shelved);

    static const archive_loader_table loaderTable = {{POLYGLUE_ABI_VERSION, sizeof(archive_loader_table)}, fetch, measure, keep, stack};
    polyglue_token loader = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token fetched = POLYGLUE_TOKEN_INIT;
    CHECK(archive_loader_bind(context, &loaderTable, NULL, destroy, &loader) == POLYGLUE_OK);
    CHECK(archive_loader_fetch(context, loader, 3, &operation) == POLYGLUE_OK);
    CHECK(archive_loader_fetch_take(operation, &fetched, NULL) == POLYGLUE_OK && polyglue_data_size(fetched, &size, NULL) == POLYGLUE_OK && size == 4);
    polyglue_data_clear(&fetched);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    uint64_t measured = 0;
    polyglue_token operation2 = POLYGLUE_TOKEN_INIT;
    CHECK(archive_loader_measure(context, loader, stored, stored, &operation2) == POLYGLUE_OK);
    CHECK(archive_loader_measure_take(operation2, &measured, NULL) == POLYGLUE_OK && measured == 8);
    CHECK(polyglue_async_operation_release(operation2, NULL) == POLYGLUE_OK);

    /* The started operation retains the DataRef owners inside the page, so the caller releases its own before the loader answers. */
    polyglue_token scratch = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_data_retain(stored, &scratch, NULL) == POLYGLUE_OK);
    const archive_page page = {{1, scratch}, {&scratch, 1}};
    polyglue_token operation3 = POLYGLUE_TOKEN_INIT;
    CHECK(archive_loader_keep(context, loader, page, &operation3) == POLYGLUE_OK);
    polyglue_data_clear(&scratch);
    uint64_t keptSize = 0;
    CHECK(keptPage.cover.present == 1 && polyglue_data_size(keptPage.cover.value, &keptSize, NULL) == POLYGLUE_OK && keptSize == 4 && keptPage.chunks.count == 1);
    CHECK(archive_loader_keep_complete(keepCompletion, keptPage) == POLYGLUE_OK);
    finish(keepCompletion, keepExecution);
    archive_page_owned keptOwned = {{0, 0, POLYGLUE_TOKEN_INIT}, {NULL, 0}};
    CHECK(archive_loader_keep_take(operation3, &keptOwned, NULL) == POLYGLUE_OK && keptOwned.cover.present == 1 && keptOwned.chunks.count == 1);
    archive_page_owned_clear(&keptOwned);
    CHECK(polyglue_async_operation_release(operation3, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(loader, NULL) == POLYGLUE_OK);

    /* A stream item retains the DataRef owners inside its page, so the producer releases its own before the consumer reads them. */
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token pages = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_stream_create(context, 2, &producer, &pages, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_subscribe(pages, &subscription, NULL) == POLYGLUE_OK && polyglue_stream_request(subscription, 2, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_retain(stored, &scratch, NULL) == POLYGLUE_OK);
    const archive_page printed = {{1, scratch}, {&scratch, 1}};
    CHECK(archive_stream_page_offer(producer, printed) == POLYGLUE_OK);
    polyglue_data_clear(&scratch);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK, NULL) == POLYGLUE_OK && polyglue_stream_release(producer, NULL) == POLYGLUE_OK);
    archive_stream_page_event pageEvent = {0, POLYGLUE_OK, {{0, POLYGLUE_TOKEN_INIT}, {NULL, 0}}, {NULL, NULL, 0}, NULL};
    uint64_t pageSize = 0;
    CHECK(archive_stream_page_take(subscription, &pageEvent) == POLYGLUE_OK && pageEvent.kind == POLYGLUE_STREAM_ITEM && pageEvent.value.cover.present == 1 && pageEvent.value.chunks.count == 1);
    CHECK(polyglue_data_size(pageEvent.value.cover.value, &pageSize, NULL) == POLYGLUE_OK && pageSize == 4 && polyglue_data_size(pageEvent.value.chunks.items[0], &pageSize, NULL) == POLYGLUE_OK && pageSize == 4);
    archive_stream_page_event_clear(&pageEvent);
    CHECK(archive_stream_page_take(subscription, &pageEvent) == POLYGLUE_OK && pageEvent.kind == POLYGLUE_STREAM_END && pageEvent.status == POLYGLUE_OK);
    archive_stream_page_event_clear(&pageEvent);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&pages);

    polyglue_data_copy_count(&after, NULL);
    CHECK(after == before);
    polyglue_data_clear(&stored);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C data values passed");
    return 0;
}
