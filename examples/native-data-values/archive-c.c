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

static polyglue_token stored = {{0, 0}, 0, 0};

static polyglue_status POLYGLUE_CALL find(void* cookie, polyglue_bytes_view name, polyglue_submit_polyglue_archive_call_archive_find submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? polyglue_archive_optional_data_ref_some(stored) : polyglue_archive_optional_data_ref_none());
}

static polyglue_status POLYGLUE_CALL load(void* cookie, polyglue_bytes_view name, polyglue_submit_polyglue_archive_call_archive_load submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, name.size == 5 ? polyglue_archive_result_8_data_ref_enum_failure_success(stored) : polyglue_archive_result_8_data_ref_enum_failure_failure(POLYGLUE_ARCHIVE_ENUM_FAILURE_MISSING));
}

static polyglue_status POLYGLUE_CALL all(void* cookie, polyglue_submit_polyglue_archive_call_archive_all submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    const polyglue_token items[3] = {stored, stored, stored};
    const polyglue_archive_list_data_ref list = {items, 3};
    (void)cookie;
    return submit(resultCookie, list);
}

static polyglue_status POLYGLUE_CALL total(void* cookie, polyglue_archive_list_data_ref chunks, uint64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 0;

    for (uint64_t index = 0; index < chunks.count; ++index) {
        uint64_t size = 0;
        CHECK(polyglue_data_size(chunks.items[index], &size) == POLYGLUE_OK);
        *result += size;
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_archive_optional_value_page page, polyglue_submit_polyglue_archive_call_archive_echo submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, page);
}

static void finish(polyglue_token completion, polyglue_token execution) {
    CHECK(polyglue_async_execution_end(execution) == POLYGLUE_OK && polyglue_async_execution_release(execution) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion) == POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL fetch(void* cookie, polyglue_token completion, polyglue_token execution, int32_t size) {
    (void)cookie;
    (void)size;
    CHECK(polyglue_archive_async_loader_fetch_complete(completion, stored) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL measure(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token data, polyglue_token extra) {
    uint64_t first = 0;
    uint64_t second = 0;
    (void)cookie;
    CHECK(polyglue_data_size(data, &first) == POLYGLUE_OK && polyglue_data_size(extra, &second) == POLYGLUE_OK);
    CHECK(polyglue_archive_async_loader_measure_complete(completion, first + second) == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

/* Each returned wrapper retains its DataRef owners, and its clear function releases them without copying the bytes. */
int main(void) {
    static const polyglue_archive_interface_archive_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_archive_interface_archive_table)}, find, load, all, total, echo};
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    const polyglue_bytes_view cover = {(const uint8_t*)"cover", 5};
    const polyglue_bytes_view other = {(const uint8_t*)"x", 1};
    const polyglue_bytes_view source = {bytes, 4};
    uint64_t before = 0;
    uint64_t after = 0;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_data_copy(context, source, &stored) == POLYGLUE_OK);
    CHECK(polyglue_archive_interface_archive_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);
    polyglue_data_copy_count(&before, NULL);

    polyglue_owned_polyglue_archive_optional_data_ref found = {0, 0, {{0, 0}, 0, 0}};
    CHECK(polyglue_archive_call_archive_find(owner, cover, &found, NULL) == POLYGLUE_OK && found.present == 1);
    polyglue_owned_polyglue_archive_optional_data_ref_clear(&found);
    CHECK(polyglue_archive_call_archive_find(owner, other, &found, NULL) == POLYGLUE_OK && found.present == 0);
    polyglue_owned_polyglue_archive_optional_data_ref_clear(&found);

    polyglue_owned_polyglue_archive_result_8_data_ref_enum_failure loaded = {0, 0, {{{0, 0}, 0, 0}}};
    CHECK(polyglue_archive_call_archive_load(owner, cover, &loaded, NULL) == POLYGLUE_OK && loaded.tag == 0);
    polyglue_owned_polyglue_archive_result_8_data_ref_enum_failure_clear(&loaded);

    polyglue_owned_polyglue_archive_list_data_ref listed = {NULL, 0};
    CHECK(polyglue_archive_call_archive_all(owner, &listed, NULL) == POLYGLUE_OK && listed.count == 3);
    const polyglue_archive_list_data_ref view = {listed.items, listed.count};
    uint64_t size = 0;
    CHECK(polyglue_archive_call_archive_total(owner, view, &size, NULL) == POLYGLUE_OK && size == 12);
    polyglue_owned_polyglue_archive_list_data_ref_clear(&listed);

    static const polyglue_archive_interface_loader_table loaderTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_archive_interface_loader_table)}, fetch, measure};
    polyglue_token loader = {{0, 0}, 0, 0};
    polyglue_token operation = {{0, 0}, 0, 0};
    polyglue_token fetched = {{0, 0}, 0, 0};
    CHECK(polyglue_archive_interface_loader_bind(context, &loaderTable, NULL, destroy, &loader) == POLYGLUE_OK);
    CHECK(polyglue_archive_call_loader_fetch(context, loader, 3, &operation) == POLYGLUE_OK);
    CHECK(polyglue_archive_async_loader_fetch_take(operation, &fetched) == POLYGLUE_OK && polyglue_data_size(fetched, &size) == POLYGLUE_OK && size == 4);
    polyglue_data_clear(&fetched);
    CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);

    uint64_t measured = 0;
    polyglue_token operation2 = {{0, 0}, 0, 0};
    CHECK(polyglue_archive_call_loader_measure(context, loader, stored, stored, &operation2) == POLYGLUE_OK);
    CHECK(polyglue_archive_async_loader_measure_take(operation2, &measured) == POLYGLUE_OK && measured == 8);
    CHECK(polyglue_async_operation_release(operation2) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(loader) == POLYGLUE_OK);

    polyglue_data_copy_count(&after, NULL);
    CHECK(after == before);
    polyglue_data_clear(&stored);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C data values passed");
    return 0;
}
