#include <stdlib.h>

#include "c-host.h"
#include "c-operations.h"
#include "c-stamp-tables.h"

C_SCALAR_OPERATIONS(date, polyglue_date)
C_SCALAR_OPERATIONS(timestamp, polyglue_timestamp)
C_SCALAR_OPERATIONS(duration, polyglue_duration)
C_SCALAR_OPERATIONS(uuid, polyglue_uuid)
C_SCALAR_OPERATIONS(level, pairs_level)
C_SCALAR_OPERATIONS(access, pairs_access)

static polyglue_status POLYGLUE_CALL next_badge(void* cookie, pairs_badge value, pairs_badge* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return c_badge_follow(value, result) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL reversed_badges(void* cookie, pairs_list_badge value, pairs_stamp_partner_reversed_badges_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;

    if (value.count == 0) {
        return submit(resultCookie, value);
    }

    pairs_badge* items = (pairs_badge*)calloc((size_t)value.count, sizeof(*items));

    if (!items) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    for (uint64_t index = 0; index < value.count; ++index) {
        items[index] = value.items[value.count - 1 - index];
    }

    const pairs_list_badge reversed = {items, value.count};
    const polyglue_status status = submit(resultCookie, reversed);
    free(items);
    return status;
}

static polyglue_status POLYGLUE_CALL distant_date(void* cookie, polyglue_date* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = c_distant_date;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL unknown_level(void* cookie, pairs_level* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = c_unknown_level;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL unknown_access(void* cookie, pairs_access* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = c_unknown_access;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_stamp_partner(polyglue_token* partner) {
    static const pairs_stamp_partner_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(pairs_stamp_partner_table)},
        next_date,
        next_timestamp,
        next_duration,
        next_uuid,
        next_level,
        next_access,
        next_badge,
        reversed_badges,
        echo_date,
        echo_timestamp,
        echo_duration,
        echo_uuid,
        echo_level,
        echo_access,
        distant_date,
        unknown_level,
        unknown_access,
    };
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_stamp_partner_bind(context, &table, NULL, destroy, partner) : status;
}
