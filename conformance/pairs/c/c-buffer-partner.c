#include <pairs/buffer-partner.h>
#include <polyglue/data.h>

#include "c-async.h"
#include "c-bytes.h"
#include "c-host.h"

/* The state of this partner. The lock guards what an async call and open share. */
static c_lock lock = C_LOCK_INIT;
static polyglue_token view_owner;
static polyglue_token kept_data;
static polyglue_completion waiting_completion;
static polyglue_token waiting_data;
static int has_waiting = 0;
static int permits = 0;

static polyglue_status keep_only(polyglue_status status, polyglue_token data) {
    if (status == POLYGLUE_OK) {
        polyglue_data_clear(&kept_data);
        kept_data = data;
    }

    return status;
}

/* Lends the view as an owner that outlives the call. The revocation ends it, so nothing reads the bytes of the caller later. */
static polyglue_status checksum(void* cookie, polyglue_bytes_view data, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    uint32_t sum = 0;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token loan = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, NULL);

    if (status == POLYGLUE_OK) {
        status = polyglue_data_lend(context, (uint8_t*)(uintptr_t)data.data, data.size, 0, &loan, NULL);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    polyglue_data_clear(&view_owner);
    status = polyglue_data_retain(loan, &view_owner, NULL);

    if (status == POLYGLUE_OK) {
        status = c_bytes_sum(view_owner, &sum);
    }

    polyglue_data_revoke(loan, NULL);
    return status == POLYGLUE_OK ? polyglue_submit(reply, &sum, sizeof(sum), details) : status;
}

static polyglue_status reads_old_view(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    uint32_t sum = 0;
    const polyglue_status status = c_bytes_sum(view_owner, &sum);
    const uint8_t readable = status == POLYGLUE_OK;
    return readable || status == POLYGLUE_STALE_HANDLE ? polyglue_submit(reply, &readable, sizeof(readable), details) : status;
}

static polyglue_status advance(void* cookie, polyglue_mutable_bytes_view data, polyglue_error_details** details) {
    (void)cookie;
    (void)details;

    for (uint64_t index = 0; index < data.size; ++index) {
        ++data.data[index];
    }

    return POLYGLUE_OK;
}

static polyglue_status keep(void* cookie, polyglue_data_ref data, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token retained = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_data_retain(data, &retained, NULL);
    return keep_only(status, retained);
}

static polyglue_status keep_slice(void* cookie, polyglue_data_ref data, int32_t offset, int32_t length, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token slice = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_data_slice(data, (uint64_t)offset, (uint64_t)length, &slice, NULL);
    return keep_only(status, slice);
}

static polyglue_status kept(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &kept_data, sizeof(kept_data), details);
}

static polyglue_status drop(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_data_clear(&kept_data);
    return POLYGLUE_OK;
}

static polyglue_status create(void* cookie, int32_t first, int32_t size, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    const polyglue_status created = c_bytes_create(first, size, &data);
    const polyglue_status status = keep_only(created, data);
    return status == POLYGLUE_OK ? polyglue_submit(reply, &kept_data, sizeof(kept_data), details) : status;
}

/* Answers with the sum. The operation keeps its data until this end. */
static polyglue_status answer(polyglue_completion completion, polyglue_data_ref data) {
    uint32_t sum = 0;
    const polyglue_status status = c_bytes_sum(data, &sum);

    if (status == POLYGLUE_OK) {
        return c_async_finish(completion, &sum, sizeof(sum));
    }

    (void)polyglue_async_fail(completion, status, polyglue_text("The bytes could not be read"), NULL);
    return polyglue_async_end(completion, NULL);
}

static polyglue_status sum_when_open(void* cookie, polyglue_data_ref data, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_open = permits > 0;

    if (is_open) {
        --permits;
    } else {
        waiting_completion = completion;
        waiting_data = data;
        has_waiting = 1;
    }

    c_lock_leave(&lock);
    return is_open ? answer(completion, data) : POLYGLUE_OK;
}

static polyglue_status open_gate(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_waiting = has_waiting;
    has_waiting = 0;
    permits += is_waiting ? 0 : 1;
    c_lock_leave(&lock);
    return is_waiting ? answer(waiting_completion, waiting_data) : POLYGLUE_OK;
}

polyglue_status c_host_buffer_partner(polyglue_token* partner) {
    static const pairs_buffer_partner_table table = {checksum, reads_old_view, advance, keep, keep_slice, kept, drop, create, sum_when_open, open_gate};
    return pairs_buffer_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
