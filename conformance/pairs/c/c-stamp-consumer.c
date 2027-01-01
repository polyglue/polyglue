#include <pairs/access.h>
#include <pairs/badge.h>
#include <pairs/level.h>
#include <pairs/stamp-partner.h>

#include "c-checks.h"
#include "c-host.h"
#include "c-stamp-tables.h"

C_TABLE_CHECK(date, stamp_partner, date, polyglue_date, C_SAME_NUMBER)
C_TABLE_CHECK(time, stamp_partner, time, polyglue_time, C_SAME_NUMBER)
C_TABLE_CHECK(timestamp, stamp_partner, timestamp, polyglue_timestamp, C_SAME_NUMBER)
C_TABLE_CHECK(duration, stamp_partner, duration, polyglue_duration, C_SAME_NUMBER)
C_TABLE_CHECK(uuid, stamp_partner, uuid, polyglue_uuid, C_SAME_BYTES)
C_TABLE_CHECK(level, stamp_partner, level, pairs_level, C_SAME_NUMBER)
C_TABLE_CHECK(access, stamp_partner, access, pairs_access, C_SAME_NUMBER)

/* Enums and flags travel as record fields and inside list elements. */
static polyglue_status verify_badges(const c_run* run) {
    const char* const usage = "record-and-collection";
    const pairs_badge low = c_badge_values[0];
    const pairs_badge high = c_badge_values[1];
    pairs_badge answer = low;
    polyglue_status status = pairs_stamp_partner_next_badge(run->partner, low, &answer, NULL);

    if (status != POLYGLUE_OK || !C_SAME_BYTES(answer, high)) {
        return fail(run, "badge", usage, status);
    }

    const pairs_badge items[] = {low, low, high};
    const pairs_badge expected[] = {high, low, low};
    const polyglue_list badges = {items, C_COUNT(items)};
    polyglue_list reversed = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    status = pairs_stamp_partner_reversed_badges(run->partner, badges, &reversed, &owner, NULL);
    const int same = status == POLYGLUE_OK && reversed.count == C_COUNT(expected) && memcmp(reversed.items, expected, sizeof(expected)) == 0;
    polyglue_value_clear(&owner);

    if (!same) {
        return fail(run, "badges", usage, status);
    }

    status = passed(run, "named-types.enum.members", usage);
    return status == POLYGLUE_OK ? passed(run, "named-types.flags.combined", usage) : status;
}

#define C_REJECTION_CHECK(name, operation, type, value, id)                                                    \
    static polyglue_status verify_##name(const c_run* run) {                                                   \
        type answer = 0;                                                                                       \
        const polyglue_status sent = pairs_stamp_partner_echo_##operation(run->partner, value, &answer, NULL); \
                                                                                                               \
        if (sent != POLYGLUE_INVALID_ARGUMENT) {                                                               \
            return fail(run, id, "input", sent);                                                               \
        }                                                                                                      \
                                                                                                               \
        const polyglue_status received = pairs_stamp_partner_##name(run->partner, &answer, NULL);              \
                                                                                                               \
        if (received == POLYGLUE_OK) {                                                                         \
            return fail(run, id, "result", received);                                                          \
        }                                                                                                      \
                                                                                                               \
        return passed(run, id, "invalid-values");                                                              \
    }

C_REJECTION_CHECK(distant_date, date, polyglue_date, c_distant_date, "time-uuid.date.out-of-range")
C_REJECTION_CHECK(unknown_level, level, pairs_level, c_unknown_level, "named-types.enum.unknown-value")
C_REJECTION_CHECK(unknown_access, access, pairs_access, c_unknown_access, "named-types.flags.unknown-bits")

polyglue_status c_host_verify_stamps(polyglue_token partner, const char* provider, char* message, size_t size) {
    static const c_check checks[] = {verify_date, verify_time, verify_timestamp, verify_duration, verify_uuid, verify_level, verify_access, verify_badges, verify_distant_date, verify_unknown_level, verify_unknown_access};
    const c_run run = {partner, provider, message, size};
    return run_checks(&run, checks, C_COUNT(checks));
}
