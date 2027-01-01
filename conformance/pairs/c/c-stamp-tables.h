#ifndef CONFORMANCE_PAIRS_C_STAMP_TABLES_H
#define CONFORMANCE_PAIRS_C_STAMP_TABLES_H

#include <pairs/access.h>
#include <pairs/badge.h>
#include <pairs/level.h>

#include "c-tables.h"

/* An empty name belongs to a value that is checked and not recorded, because its case has one more value after it. */
static const char* const c_date_names[] = {"time-uuid.date.calendar", "time-uuid.date.timezone-independence"};
static const char* const c_time_names[] = {"time-uuid.time.time-of-day", "time-uuid.time.end-of-day"};
static const char* const c_timestamp_names[] = {"time-uuid.timestamp.utc-instant", "time-uuid.timestamp.precision"};
static const char* const c_duration_names[] = {"time-uuid.duration.precision", "time-uuid.duration.negative"};
static const char* const c_uuid_names[] = {"", "time-uuid.uuid.canonical-bytes"};
static const char* const c_level_names[] = {"", "", "named-types.enum.members"};
static const char* const c_access_names[] = {"", "", "named-types.flags.combined"};

/* 2024-02-29 and 9999-12-31 as days since 1970-01-01. */
static const polyglue_date c_date_values[] = {19782, 2932896};
/* 09:30 and 23:59:59.999999 as microseconds since midnight. */
static const polyglue_time c_time_values[] = {INT64_C(34200000000), POLYGLUE_TIME_MAX};
/* 2001-09-09T01:46:40Z and one millisecond before 1970. */
static const polyglue_timestamp c_timestamp_values[] = {INT64_C(1000000000000000), -1000};
/* Two days and one microsecond, and a second and a half and one microsecond back. */
static const polyglue_duration c_duration_values[] = {INT64_C(172800000001000), INT64_C(-1500001000)};
static const polyglue_uuid c_uuid_values[] = {{{255, 238, 221, 204, 187, 170, 73, 136, 135, 102, 85, 68, 51, 34, 17, 0}}, {{0, 17, 34, 51, 68, 85, 70, 119, 136, 153, 170, 187, 204, 221, 238, 255}}};
static const pairs_level c_level_values[] = {PAIRS_LEVEL_LOW, PAIRS_LEVEL_MIDDLE, PAIRS_LEVEL_HIGH};
static const pairs_access c_access_values[] = {0, PAIRS_ACCESS_BACK, PAIRS_ACCESS_FRONT | PAIRS_ACCESS_ROOF};
static const pairs_badge c_badge_values[] = {{PAIRS_LEVEL_LOW, PAIRS_ACCESS_FRONT | PAIRS_ACCESS_ROOF}, {PAIRS_LEVEL_HIGH, 0}};

C_FOLLOW(c_date, polyglue_date, C_SAME_NUMBER)
C_FOLLOW(c_time, polyglue_time, C_SAME_NUMBER)
C_FOLLOW(c_timestamp, polyglue_timestamp, C_SAME_NUMBER)
C_FOLLOW(c_duration, polyglue_duration, C_SAME_NUMBER)
C_FOLLOW(c_uuid, polyglue_uuid, C_SAME_BYTES)
C_FOLLOW(c_level, pairs_level, C_SAME_NUMBER)
C_FOLLOW(c_access, pairs_access, C_SAME_NUMBER)
C_FOLLOW(c_badge, pairs_badge, C_SAME_BYTES)

static const polyglue_date c_distant_date = POLYGLUE_DATE_MAX + 1;
static const pairs_level c_unknown_level = 99;
static const pairs_access c_unknown_access = 4;

#endif
