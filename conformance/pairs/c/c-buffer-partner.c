#include <polyglue/data.h>

#include "c-bytes.h"
#include "c-host.h"
#include "c-thread.h"

/* The state of this partner. The lock guards what an async call and open share. */
static c_lock lock = C_LOCK_INIT;
static polyglue_token view_owner;
static polyglue_token kept_data;
static polyglue_token waiting_completion;
static polyglue_token waiting_execution;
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
static polyglue_status POLYGLUE_CALL checksum(void* cookie, polyglue_bytes_view data, uint32_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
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
        status = c_bytes_sum(view_owner, result);
    }

    polyglue_data_revoke(loan, NULL);
    return status;
}

static polyglue_status POLYGLUE_CALL reads_old_view(void* cookie, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    uint32_t sum = 0;
    const polyglue_status status = c_bytes_sum(view_owner, &sum);
    *result = status == POLYGLUE_OK;
    return status == POLYGLUE_STALE_HANDLE ? POLYGLUE_OK : status;
}

static polyglue_status POLYGLUE_CALL advance(void* cookie, polyglue_mutable_bytes_view data, polyglue_error_details** details) {
    (void)cookie;
    (void)details;

    for (uint64_t index = 0; index < data.size; ++index) {
        ++data.data[index];
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL keep(void* cookie, polyglue_token data, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token retained = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_data_retain(data, &retained, NULL);
    return keep_only(status, retained);
}

static polyglue_status POLYGLUE_CALL keep_slice(void* cookie, polyglue_token data, int32_t offset, int32_t length, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token slice = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_data_slice(data, (uint64_t)offset, (uint64_t)length, &slice, NULL);
    return keep_only(status, slice);
}

static polyglue_status POLYGLUE_CALL kept(void* cookie, pairs_buffer_partner_kept_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, kept_data);
}

static polyglue_status POLYGLUE_CALL drop(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_data_clear(&kept_data);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL create(void* cookie, int32_t first, int32_t size, pairs_buffer_partner_create_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    const polyglue_status created = c_bytes_create(first, size, &data);
    const polyglue_status status = keep_only(created, data);
    return status == POLYGLUE_OK ? submit(resultCookie, kept_data) : status;
}

/* Answers with the sum and releases everything that the operation held. */
static polyglue_status answer(polyglue_token completion, polyglue_token execution, polyglue_token data) {
    uint32_t sum = 0;
    polyglue_status status = c_bytes_sum(data, &sum);
    status = status == POLYGLUE_OK ? pairs_buffer_partner_sum_when_open_complete(completion, sum) : pairs_buffer_partner_sum_when_open_fail(completion, status);
    polyglue_data_release(data, NULL);
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return status;
}

static polyglue_status POLYGLUE_CALL sum_when_open(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_token data) {
    (void)cookie;
    polyglue_token retained = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_data_retain(data, &retained, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    c_lock_enter(&lock);
    const int is_open = permits > 0;

    if (is_open) {
        --permits;
    } else {
        waiting_completion = completion;
        waiting_execution = execution;
        waiting_data = retained;
        has_waiting = 1;
    }

    c_lock_leave(&lock);
    return is_open ? answer(completion, execution, retained) : POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL open_gate(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_lock_enter(&lock);
    const int is_waiting = has_waiting;
    has_waiting = 0;
    permits += is_waiting ? 0 : 1;
    c_lock_leave(&lock);
    return is_waiting ? answer(waiting_completion, waiting_execution, waiting_data) : POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_buffer_partner(polyglue_token* partner) {
    static const pairs_buffer_partner_table table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_buffer_partner_table)}, checksum, reads_old_view, advance, keep, keep_slice, kept, drop, create, sum_when_open, open_gate};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_buffer_partner_bind(context, &table, NULL, destroy, partner) : status;
}
