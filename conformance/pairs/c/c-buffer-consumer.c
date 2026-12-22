#include "c-bytes.h"
#include "c-checks.h"
#include "c-host.h"
#include "c-thread.h"

static const char* const c_borrowed_usage = "borrowed-data";
static const char* const c_owned_usage = "owned-data";

typedef struct c_lent_sum {
    polyglue_token partner;
    uint32_t sum;
} c_lent_sum;

static polyglue_status finish(const c_run* run, int same, const char* name, const char* usage) {
    return same ? passed(run, name, usage) : fail(run, name, usage, POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL lend_checksum(void* cookie, polyglue_bytes_view view) {
    c_lent_sum* const call = (c_lent_sum*)cookie;
    return pairs_buffer_partner_checksum(call->partner, view, &call->sum, NULL);
}

static polyglue_status POLYGLUE_CALL lend_advance(void* cookie, polyglue_mutable_bytes_view view) {
    return pairs_buffer_partner_advance(*(const polyglue_token*)cookie, view, NULL);
}

static polyglue_status verify_views(const c_run* run) {
    c_lent_sum call = {run->partner, 0};
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    polyglue_token slice = POLYGLUE_TOKEN_INIT;
    uint8_t readable = 1;
    C_EXPECT(c_bytes_create(3, 100, &data));
    C_EXPECT(polyglue_data_read(data, lend_checksum, &call, NULL));
    C_EXPECT(finish(run, call.sum == 5250, "buffers.data-view.scoped-view", c_borrowed_usage));
    C_EXPECT(pairs_buffer_partner_reads_old_view(run->partner, &readable, NULL));
    C_EXPECT(finish(run, !readable, "buffers.data-view.rejected-escape", c_borrowed_usage));
    C_EXPECT(polyglue_data_write(data, lend_advance, (void*)(uintptr_t)&run->partner, NULL));
    const int advanced = c_bytes_are(data, 4, 100);
    C_EXPECT(polyglue_data_slice(data, 0, 4, &slice, NULL));
    const polyglue_status shared = polyglue_data_write(data, lend_advance, (void*)(uintptr_t)&run->partner, NULL);
    const int untouched = c_bytes_are(data, 4, 100);
    polyglue_data_clear(&slice);
    C_EXPECT(polyglue_data_write(data, lend_advance, (void*)(uintptr_t)&run->partner, NULL));
    const int alone = c_bytes_are(data, 5, 100);
    polyglue_data_clear(&data);
    return finish(run, advanced && shared == POLYGLUE_INVALID_STATE && untouched && alone, "buffers.mutable-data-view.mutation-exclusivity", c_borrowed_usage);
}

static polyglue_status verify_retention(const c_run* run) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    polyglue_token slice = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    uint32_t sum = 0;
    polyglue_status status = POLYGLUE_NOT_READY;
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(c_bytes_create(3, 100, &data));
    C_EXPECT(pairs_buffer_partner_sum_when_open(context, run->partner, data, &operation));
    polyglue_data_clear(&data);
    C_EXPECT(pairs_buffer_partner_open(run->partner, NULL));

    for (int patience = 10000; patience > 0 && status == POLYGLUE_NOT_READY; --patience) {
        status = pairs_buffer_partner_sum_when_open_take(operation, &sum, NULL);
        c_thread_pause();
    }

    polyglue_async_operation_release(operation, NULL);
    C_EXPECT(status);
    C_EXPECT(finish(run, sum == 5250, "buffers.data-ref.async-retention", c_owned_usage));
    C_EXPECT(c_bytes_create(3, 100, &data));
    C_EXPECT(pairs_buffer_partner_keep_slice(run->partner, data, 10, 20, NULL));
    polyglue_data_clear(&data);
    C_EXPECT(pairs_buffer_partner_kept(run->partner, &slice, NULL));
    const int same = c_bytes_are(slice, 13, 20);
    polyglue_data_clear(&slice);
    C_EXPECT(pairs_buffer_partner_drop(run->partner, NULL));
    return finish(run, same, "buffers.data-ref.retained-slice", c_owned_usage);
}

static polyglue_status verify_copies(const c_run* run) {
    static const uint8_t bytes[] = {7, 8, 9};
    const polyglue_bytes_view view = {bytes, sizeof(bytes)};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    polyglue_token returned = POLYGLUE_TOKEN_INIT;
    polyglue_token copy = POLYGLUE_TOKEN_INIT;
    uint64_t before = 0;
    uint64_t shared = 0;
    uint64_t after = 0;
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(c_bytes_create(3, 100, &data));
    polyglue_data_copy_count(&before, NULL);
    C_EXPECT(pairs_buffer_partner_keep(run->partner, data, NULL));
    C_EXPECT(pairs_buffer_partner_kept(run->partner, &returned, NULL));
    polyglue_data_copy_count(&shared, NULL);
    C_EXPECT(polyglue_data_copy(context, view, &copy, NULL));
    polyglue_data_copy_count(&after, NULL);
    const int same = c_bytes_are(returned, 3, 100) && c_bytes_are(copy, 7, 3);
    polyglue_data_clear(&copy);
    polyglue_data_clear(&returned);
    polyglue_data_clear(&data);
    C_EXPECT(pairs_buffer_partner_drop(run->partner, NULL));
    return finish(run, same && shared == before && after == before + 1, "buffers.data-ref.copy-count", c_owned_usage);
}

static polyglue_status verify_release(const c_run* run) {
    c_range range = {60, 100};
    polyglue_token created = POLYGLUE_TOKEN_INIT;
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    int32_t before = 0;
    int32_t held = 0;
    int32_t after = 0;
    C_EXPECT(pairs_buffer_partner_create(run->partner, 40, 16, &created, NULL));
    C_EXPECT(c_bytes_create(3, 100, &data));
    C_EXPECT(pairs_buffer_partner_keep(run->partner, data, NULL));
    const polyglue_status shared = polyglue_data_write(data, c_bytes_fill, &range, NULL);
    C_EXPECT(pairs_buffer_partner_drop(run->partner, NULL));
    const polyglue_status alone = polyglue_data_write(data, c_bytes_fill, &range, NULL);
    const int same = c_bytes_are(created, 40, 16) && c_bytes_are(data, 60, 100);
    polyglue_data_clear(&created);
    polyglue_data_clear(&data);
    C_EXPECT(finish(run, same && shared == POLYGLUE_INVALID_STATE && alone == POLYGLUE_OK, "buffers.data-ref.owner-release", c_owned_usage));
    C_EXPECT(pairs_roster_freed_count(&before, NULL));
    C_EXPECT(pairs_roster_tracked_data(&data, NULL));
    C_EXPECT(pairs_buffer_partner_keep(run->partner, data, NULL));
    polyglue_data_clear(&data);
    C_EXPECT(pairs_roster_freed_count(&held, NULL));
    C_EXPECT(pairs_buffer_partner_drop(run->partner, NULL));
    C_EXPECT(pairs_roster_freed_count(&after, NULL));
    return finish(run, held == before && after == before + 1, "buffers.data-ref.teardown", c_owned_usage);
}

polyglue_status c_host_verify_buffers(polyglue_token partner, const char* provider, char* message, size_t size) {
    static const c_check checks[] = {verify_views, verify_retention, verify_copies, verify_release};
    const c_run run = {partner, provider, message, size};
    return run_checks(&run, checks, C_COUNT(checks));
}
