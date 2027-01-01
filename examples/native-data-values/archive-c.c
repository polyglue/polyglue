#include <archive/archive.h>
#include <archive/failure.h>
#include <archive/loader.h>
#include <archive/page.h>
#include <archive/press.h>
#include <archive/shelf.h>
#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static uint64_t size_of(polyglue_token data) {
    uint64_t size = 0;
    CHECK(polyglue_data_size(data, &size, NULL) == POLYGLUE_OK);
    return size;
}

/* The archive holds one cover, whose token is its cookie, under the name "cover". */
static int is_cover(polyglue_bytes_view name) {
    return name.size == 5 && memcmp(name.data, "cover", 5) == 0;
}

static polyglue_status find(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_token* found = is_cover(name) ? cookie : NULL;
    return polyglue_submit(reply, &found, sizeof(found), details);
}

static polyglue_status load(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    static const archive_failure missing = ARCHIVE_FAILURE_MISSING;
    const polyglue_result success = {0, cookie};
    const polyglue_result failure = {1, &missing};
    return polyglue_submit(reply, is_cover(name) ? &success : &failure, sizeof(polyglue_result), details);
}

static polyglue_status all(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_token cover = *(const polyglue_token*)cookie;
    const polyglue_token items[3] = {cover, cover, cover};
    const polyglue_list list = {items, 3};
    return polyglue_submit(reply, &list, sizeof(list), details);
}

static polyglue_status total(void* cookie, polyglue_list chunks, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_token* items = chunks.items;
    uint64_t size = 0;

    for (uint64_t index = 0; index < chunks.count; ++index) {
        size += size_of(items[index]);
    }

    return polyglue_submit(reply, &size, sizeof(size), details);
}

static polyglue_status echo(void* cookie, const archive_page* page, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &page, sizeof(page), details);
}

static polyglue_status shelve(void* cookie, archive_shelf shelf, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &shelf, sizeof(shelf), details);
}

/* The loader fetches the cover and keeps the last page it was given until the check answers it. */
typedef struct Loader {
    polyglue_token cover;
    polyglue_completion completion;
    archive_page page;
} Loader;

static polyglue_status answer(polyglue_completion completion, const void* result, uint64_t size, polyglue_error_details** details) {
    CHECK(polyglue_async_complete(completion, result, size, NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

static polyglue_status fetch(void* cookie, int32_t size, polyglue_completion completion, polyglue_error_details** details) {
    (void)size;
    const Loader* loader = cookie;
    return answer(completion, &loader->cover, sizeof(loader->cover), details);
}

static polyglue_status measure(void* cookie, polyglue_token data, polyglue_token extra, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    const uint64_t size = size_of(data) + size_of(extra);
    return answer(completion, &size, sizeof(size), details);
}

static polyglue_status keep(void* cookie, archive_page page, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    Loader* loader = cookie;
    loader->completion = completion;
    loader->page = page;
    return POLYGLUE_OK;
}

static polyglue_status stack(void* cookie, polyglue_list shelves, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    const archive_shelf* items = shelves.items;
    const archive_shelf* top = shelves.count > 0 ? &items[shelves.count - 1] : NULL;
    return answer(completion, &top, sizeof(top), details);
}

/* The press gives the source of its stream away and keeps the producer, which is its cookie. */
static polyglue_status pages(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_create(context, 2, cookie, &source, NULL) == POLYGLUE_OK);
    return polyglue_submit(reply, &source, sizeof(source), details);
}

/* A page with its cover and one chunk of the same four bytes. */
static int is_page(archive_page page) {
    return page.cover != NULL && size_of(*page.cover) == 4 && page.chunks.count == 1 && size_of(*(const polyglue_token*)page.chunks.items) == 4;
}

/* Each result keeps its buffers until its owner is released. */
static void check_archive(polyglue_token* cover) {
    static const archive_table table = {find, load, all, total, echo, shelve};
    polyglue_token archive = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(archive_implement(&table, cover, NULL, NULL, &archive, NULL) == POLYGLUE_OK);

    const polyglue_token* found = NULL;
    CHECK(archive_find(archive, polyglue_text("cover"), &found, &owner, NULL) == POLYGLUE_OK && found != NULL && size_of(*found) == 4);
    polyglue_value_clear(&owner);
    CHECK(archive_find(archive, polyglue_text("x"), &found, &owner, NULL) == POLYGLUE_OK && found == NULL);
    polyglue_value_clear(&owner);

    polyglue_result loaded = {0, NULL};
    CHECK(archive_load(archive, polyglue_text("cover"), &loaded, &owner, NULL) == POLYGLUE_OK && loaded.failed == 0 && size_of(*(const polyglue_token*)loaded.value) == 4);
    polyglue_value_clear(&owner);
    CHECK(archive_load(archive, polyglue_text("x"), &loaded, &owner, NULL) == POLYGLUE_OK && loaded.failed == 1 && *(const archive_failure*)loaded.value == ARCHIVE_FAILURE_MISSING);
    polyglue_value_clear(&owner);

    polyglue_list listed = {NULL, 0};
    uint64_t size = 0;
    CHECK(archive_all(archive, &listed, &owner, NULL) == POLYGLUE_OK && listed.count == 3);
    CHECK(archive_total(archive, listed, &size, NULL) == POLYGLUE_OK && size == 12);
    polyglue_value_clear(&owner);

    const archive_page page = {cover, {cover, 1}};
    const archive_page* echoed = NULL;
    CHECK(archive_echo(archive, &page, &echoed, &owner, NULL) == POLYGLUE_OK && echoed != NULL && is_page(*echoed));
    polyglue_value_clear(&owner);

    const archive_shelf coverShelf = {ARCHIVE_SHELF_COVER, cover};
    archive_shelf shelved = {ARCHIVE_SHELF_EMPTY, NULL};
    CHECK(archive_shelve(archive, coverShelf, &shelved, &owner, NULL) == POLYGLUE_OK && shelved.tag == ARCHIVE_SHELF_COVER && size_of(*(const polyglue_token*)shelved.value) == 4);
    polyglue_value_clear(&owner);
    CHECK(polyglue_provider_release(archive, NULL) == POLYGLUE_OK);
}

static void check_loader(polyglue_token cover) {
    static const archive_loader_table table = {fetch, measure, keep, stack};
    static const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    Loader state = {.cover = cover};
    polyglue_token loader = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(archive_loader_implement(&table, &state, NULL, NULL, &loader, NULL) == POLYGLUE_OK);

    polyglue_token fetched = POLYGLUE_TOKEN_INIT;
    CHECK(archive_loader_fetch(loader, 3, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &fetched, sizeof(fetched), NULL, NULL) == POLYGLUE_OK && size_of(fetched) == 4);
    polyglue_data_clear(&fetched);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    uint64_t measured = 0;
    CHECK(archive_loader_measure(loader, cover, cover, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &measured, sizeof(measured), NULL, NULL) == POLYGLUE_OK && measured == 8);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    /* The started call keeps the buffers inside the page, so the caller releases its own before the loader answers. */
    operation = empty;
    polyglue_token scratch = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_data_retain(cover, &scratch, NULL) == POLYGLUE_OK);
    const archive_page page = {&scratch, {&scratch, 1}};
    archive_page kept = {NULL, {NULL, 0}};
    CHECK(archive_loader_keep(loader, page, &operation, NULL) == POLYGLUE_OK);
    polyglue_data_clear(&scratch);
    CHECK(is_page(state.page));
    CHECK(answer(state.completion, &state.page, sizeof(state.page), NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &kept, sizeof(kept), &owner, NULL) == POLYGLUE_OK && is_page(kept));
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    const archive_shelf shelves[2] = {{ARCHIVE_SHELF_EMPTY, NULL}, {ARCHIVE_SHELF_COVER, &cover}};
    const polyglue_list stacked = {shelves, 2};
    const archive_shelf* top = NULL;
    CHECK(archive_loader_stack(loader, stacked, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &top, sizeof(top), &owner, NULL) == POLYGLUE_OK);
    CHECK(top != NULL && top->tag == ARCHIVE_SHELF_COVER && size_of(*(const polyglue_token*)top->value) == 4);
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(loader, NULL) == POLYGLUE_OK);
}

/* A stream item keeps the buffers inside its page, so the producer releases its own before the reader takes them. */
static void check_press(polyglue_token cover) {
    static const archive_press_table table = {pages};
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token press = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    CHECK(archive_press_implement(&table, &producer, NULL, NULL, &press, NULL) == POLYGLUE_OK);
    CHECK(archive_press_pages(press, &source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_subscribe(source, &subscription, NULL) == POLYGLUE_OK && polyglue_stream_request(subscription, 2, NULL) == POLYGLUE_OK);

    polyglue_token scratch = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_data_retain(cover, &scratch, NULL) == POLYGLUE_OK);
    const archive_page printed = {&scratch, {&scratch, 1}};
    CHECK(polyglue_stream_offer(producer, &printed, sizeof(printed), NULL) == POLYGLUE_OK);
    polyglue_data_clear(&scratch);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK, NULL) == POLYGLUE_OK);
    polyglue_stream_clear(&producer);

    archive_page page = {NULL, {NULL, 0}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    uint8_t present = 0;
    CHECK(polyglue_stream_take(subscription, &present, &page, sizeof(page), &owner, NULL) == POLYGLUE_OK && present == 1 && is_page(page));
    polyglue_value_clear(&owner);
    CHECK(polyglue_stream_take(subscription, &present, &page, sizeof(page), &owner, NULL) == POLYGLUE_OK && present == 0);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&source);
    CHECK(polyglue_provider_release(press, NULL) == POLYGLUE_OK);
}

/* A DataRef crosses in every position as a reference to the same bytes, which nothing copies. */
int main(void) {
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    const polyglue_bytes_view source = {bytes, 4};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token cover = POLYGLUE_TOKEN_INIT;
    uint64_t before = 0;
    uint64_t after = 0;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_copy(context, source, &cover, NULL) == POLYGLUE_OK);
    polyglue_data_copy_count(&before, NULL);

    check_archive(&cover);
    check_loader(cover);
    check_press(cover);

    polyglue_data_copy_count(&after, NULL);
    CHECK(after == before);
    polyglue_data_clear(&cover);
    puts("C data values passed");
    return 0;
}
