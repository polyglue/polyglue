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

static pg_token stored = {{0, 0}, 0, 0};

static pg_status PG_CALL find(void *cookie, pg_bytes_view name, polyglue_submit_pg_archive_call_archive_find submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, name.size == 5 ? pg_archive_optional_data_ref_some(stored) : pg_archive_optional_data_ref_none());
}

static pg_status PG_CALL load(void *cookie, pg_bytes_view name, polyglue_submit_pg_archive_call_archive_load submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, name.size == 5 ? pg_archive_result_8_data_ref_enum_failure_success(stored) : pg_archive_result_8_data_ref_enum_failure_failure(PG_ARCHIVE_ENUM_FAILURE_MISSING));
}

static pg_status PG_CALL all(void *cookie, polyglue_submit_pg_archive_call_archive_all submit, void *result_cookie) {
    const pg_token items[3] = {stored, stored, stored};
    const pg_archive_list_data_ref list = {items, 3};
    (void)cookie;
    return submit(result_cookie, list);
}

static pg_status PG_CALL total(void *cookie, pg_archive_list_data_ref chunks, uint64_t *result) {
    (void)cookie;
    *result = 0;

    for (uint64_t index = 0; index < chunks.count; ++index) {
        uint64_t size = 0;
        CHECK(pg_data_size(chunks.items[index], &size) == PG_OK);
        *result += size;
    }

    return PG_OK;
}

static pg_status PG_CALL echo(void *cookie, pg_archive_optional_value_page page, polyglue_submit_pg_archive_call_archive_echo submit, void *result_cookie) {
    (void)cookie;
    return submit(result_cookie, page);
}

static void finish(pg_token completion, pg_token execution) {
    CHECK(pg_async_execution_end(execution) == PG_OK && pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
}

static pg_status PG_CALL fetch(void *cookie, pg_token completion, pg_token execution, int32_t size) {
    (void)cookie;
    (void)size;
    CHECK(pg_archive_async_loader_fetch_complete(completion, stored) == PG_OK);
    finish(completion, execution);
    return PG_OK;
}

static pg_status PG_CALL measure(void *cookie, pg_token completion, pg_token execution, pg_token data, pg_token extra) {
    uint64_t first = 0;
    uint64_t second = 0;
    (void)cookie;
    CHECK(pg_data_size(data, &first) == PG_OK && pg_data_size(extra, &second) == PG_OK);
    CHECK(pg_archive_async_loader_measure_complete(completion, first + second) == PG_OK);
    finish(completion, execution);
    return PG_OK;
}

static void PG_CALL destroy(void *cookie) {
    (void)cookie;
}

/* Each returned wrapper retains its DataRef owners, and _clear releases them without copying the bytes. */
int main(void) {
    static const pg_archive_interface_archive_table table = {{PG_ABI_VERSION, sizeof(pg_archive_interface_archive_table)}, find, load, all, total, echo};
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    pg_token context = {{0, 0}, 0, 0};
    pg_token owner = {{0, 0}, 0, 0};
    const pg_bytes_view cover = {(const uint8_t *)"cover", 5};
    const pg_bytes_view other = {(const uint8_t *)"x", 1};
    const pg_bytes_view source = {bytes, 4};
    uint64_t before = 0;
    uint64_t after = 0;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_data_copy(context, source, &stored) == PG_OK);
    CHECK(pg_archive_interface_archive_bind(context, &table, NULL, destroy, &owner) == PG_OK);
    pg_data_copy_count(&before, NULL);

    polyglue_owned_pg_archive_optional_data_ref found = {0, 0, {{0, 0}, 0, 0}};
    CHECK(pg_archive_call_archive_find(owner, cover, &found) == PG_OK && found.present == 1);
    polyglue_owned_pg_archive_optional_data_ref_clear(&found);
    CHECK(pg_archive_call_archive_find(owner, other, &found) == PG_OK && found.present == 0);
    polyglue_owned_pg_archive_optional_data_ref_clear(&found);

    polyglue_owned_pg_archive_result_8_data_ref_enum_failure loaded = {0, 0, {{{0, 0}, 0, 0}}};
    CHECK(pg_archive_call_archive_load(owner, cover, &loaded) == PG_OK && loaded.tag == 0);
    polyglue_owned_pg_archive_result_8_data_ref_enum_failure_clear(&loaded);

    polyglue_owned_pg_archive_list_data_ref listed = {NULL, 0};
    CHECK(pg_archive_call_archive_all(owner, &listed) == PG_OK && listed.count == 3);
    const pg_archive_list_data_ref view = {listed.items, listed.count};
    uint64_t size = 0;
    CHECK(pg_archive_call_archive_total(owner, view, &size) == PG_OK && size == 12);
    polyglue_owned_pg_archive_list_data_ref_clear(&listed);

    static const pg_archive_interface_loader_table loader_table = {{PG_ABI_VERSION, sizeof(pg_archive_interface_loader_table)}, fetch, measure};
    pg_token loader = {{0, 0}, 0, 0};
    pg_token operation = {{0, 0}, 0, 0};
    pg_token fetched = {{0, 0}, 0, 0};
    CHECK(pg_archive_interface_loader_bind(context, &loader_table, NULL, destroy, &loader) == PG_OK);
    CHECK(pg_archive_call_loader_fetch(context, loader, 3, &operation) == PG_OK);
    CHECK(pg_archive_async_loader_fetch_take(operation, &fetched) == PG_OK && pg_data_size(fetched, &size) == PG_OK && size == 4);
    pg_data_clear(&fetched);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    uint64_t measured = 0;
    pg_token operation2 = {{0, 0}, 0, 0};
    CHECK(pg_archive_call_loader_measure(context, loader, stored, stored, &operation2) == PG_OK);
    CHECK(pg_archive_async_loader_measure_take(operation2, &measured) == PG_OK && measured == 8);
    CHECK(pg_async_operation_release(operation2) == PG_OK);
    CHECK(pg_provider_release(loader) == PG_OK);

    pg_data_copy_count(&after, NULL);
    CHECK(after == before);
    pg_data_clear(&stored);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C data values passed");
    return 0;
}
