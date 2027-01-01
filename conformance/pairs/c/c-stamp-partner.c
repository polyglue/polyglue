#include <pairs/access.h>
#include <pairs/badge.h>
#include <pairs/level.h>
#include <pairs/stamp-partner.h>
#include <stdlib.h>

#include "c-host.h"
#include "c-operations.h"
#include "c-stamp-tables.h"

C_SCALAR_OPERATIONS(date, polyglue_date)
C_SCALAR_OPERATIONS(time, polyglue_time)
C_SCALAR_OPERATIONS(timestamp, polyglue_timestamp)
C_SCALAR_OPERATIONS(duration, polyglue_duration)
C_SCALAR_OPERATIONS(uuid, polyglue_uuid)
C_SCALAR_OPERATIONS(level, pairs_level)
C_SCALAR_OPERATIONS(access, pairs_access)

static polyglue_status next_badge(void* cookie, pairs_badge value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    pairs_badge next = value;
    return c_badge_follow(value, &next) ? polyglue_submit(reply, &next, sizeof(next), details) : c_refuse(details);
}

static polyglue_status reversed_badges(void* cookie, polyglue_list value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const pairs_badge* const badges = (const pairs_badge*)value.items;
    pairs_badge* const items = (pairs_badge*)calloc((size_t)value.count + 1, sizeof(*items));

    if (!items) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    for (uint64_t index = 0; index < value.count; ++index) {
        items[index] = badges[value.count - 1 - index];
    }

    const polyglue_list reversed = {items, value.count};
    const polyglue_status status = polyglue_submit(reply, &reversed, sizeof(reversed), details);
    free(items);
    return status;
}

static polyglue_status distant_date(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &c_distant_date, sizeof(c_distant_date), details);
}

static polyglue_status unknown_level(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &c_unknown_level, sizeof(c_unknown_level), details);
}

static polyglue_status unknown_access(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &c_unknown_access, sizeof(c_unknown_access), details);
}

polyglue_status c_host_stamp_partner(polyglue_token* partner) {
    static const pairs_stamp_partner_table table = {
        next_date,
        next_time,
        next_timestamp,
        next_duration,
        next_uuid,
        next_level,
        next_access,
        next_badge,
        reversed_badges,
        echo_date,
        echo_time,
        echo_timestamp,
        echo_duration,
        echo_uuid,
        echo_level,
        echo_access,
        distant_date,
        unknown_level,
        unknown_access,
    };
    return pairs_stamp_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
