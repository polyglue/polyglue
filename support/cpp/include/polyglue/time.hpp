#ifndef POLYGLUE_TIME_HPP
#define POLYGLUE_TIME_HPP

#include <polyglue/abi.h>
#include <polyglue/time.h>

#include <chrono>
#include <polyglue/runtime-error.hpp>

namespace polyglue {

using Timestamp = std::chrono::sys_time<std::chrono::microseconds>;

class Time {
   public:
    // A date converts through epoch days, so a calendar date never moves with the host time zone.
    static std::chrono::year_month_day dateFromDays(polyglue_date days) {
        if (!polyglue_private_valid_polyglue_date(days)) {
            throw RuntimeError(POLYGLUE_INVALID_DESCRIPTOR);
        }

        return std::chrono::year_month_day{std::chrono::sys_days{std::chrono::days{days}}};
    }

    // An impossible calendar date fails conversion. The C boundary checks the year range on each side of a call.
    static polyglue_date daysFromDate(const std::chrono::year_month_day& date) {
        if (!date.ok()) {
            throw RuntimeError(POLYGLUE_CONVERSION_FAILED);
        }

        return std::chrono::sys_days{date}.time_since_epoch().count();
    }
};

}  // namespace polyglue

#endif
