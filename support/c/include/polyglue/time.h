#ifndef POLYGLUE_TIME_H
#define POLYGLUE_TIME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A date counts days since 1970-01-01 in the proleptic Gregorian calendar, limited to years 0001 to 9999. */
typedef int64_t polyglue_date;
/* A time counts microseconds since midnight, from 00:00 to 23:59:59.999999, without a date or time zone. */
typedef int64_t polyglue_time;
/* A timestamp counts UTC microseconds since 1970-01-01T00:00:00Z without leap seconds. */
typedef int64_t polyglue_timestamp;
/* A duration counts signed elapsed nanoseconds. */
typedef int64_t polyglue_duration;

#define POLYGLUE_DATE_MIN INT64_C(-719162)
#define POLYGLUE_DATE_MAX INT64_C(2932896)
#define POLYGLUE_TIME_MAX INT64_C(86399999999)

static inline int polyglue_private_valid_polyglue_date(polyglue_date days) {
    return days >= POLYGLUE_DATE_MIN && days <= POLYGLUE_DATE_MAX;
}

static inline int polyglue_private_valid_polyglue_time(polyglue_time microseconds) {
    return microseconds >= 0 && microseconds <= POLYGLUE_TIME_MAX;
}

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Date = polyglue_date;
using Time = polyglue_time;
using Timestamp = polyglue_timestamp;
using Duration = polyglue_duration;
inline constexpr auto dateMin = POLYGLUE_DATE_MIN;
inline constexpr auto dateMax = POLYGLUE_DATE_MAX;
inline constexpr auto timeMax = POLYGLUE_TIME_MAX;

}  // namespace polyglue::abi
#endif

#endif
