#ifndef POLYGLUE_TIME_H
#define POLYGLUE_TIME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A date counts days since 1970-01-01 in the proleptic Gregorian calendar, limited to years 0001 to 9999. */
typedef int64_t pg_date;
/* A timestamp counts UTC microseconds since 1970-01-01T00:00:00Z without leap seconds. */
typedef int64_t pg_timestamp;
/* A duration counts signed elapsed nanoseconds. */
typedef int64_t pg_duration;

#define PG_DATE_MIN INT64_C(-719162)
#define PG_DATE_MAX INT64_C(2932896)

static inline int polyglue_private_valid_pg_date(pg_date days) {
    return days >= PG_DATE_MIN && days <= PG_DATE_MAX;
}

#ifdef __cplusplus
}
#endif

#endif
