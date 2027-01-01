#include <cmath>
#include <polyglue/objc/failures.hpp>
#include <polyglue/objc/times.hpp>
#include <polyglue/objc/values.hpp>

namespace polyglue::objc {

NSDateComponents *Times::date(std::chrono::year_month_day value) {
    if (!value.ok() || value.year() < std::chrono::year(1) || value.year() > std::chrono::year(9999)) {
        Failures::refuse("A date is outside the calendar");
    }

    NSDateComponents *components = [[NSDateComponents alloc] init];
    components.year = static_cast<int>(value.year());
    components.month = static_cast<unsigned>(value.month());
    components.day = static_cast<unsigned>(value.day());
    return components;
}

NSDateComponents *Times::time(std::chrono::microseconds value) {
    if (value < std::chrono::microseconds(0) || value >= std::chrono::days(1)) {
        Failures::refuse("A time is outside the day");
    }

    const std::chrono::hh_mm_ss time{value};
    NSDateComponents *components = [[NSDateComponents alloc] init];
    components.hour = static_cast<NSInteger>(time.hours().count());
    components.minute = static_cast<NSInteger>(time.minutes().count());
    components.second = static_cast<NSInteger>(time.seconds().count());
    components.nanosecond = static_cast<NSInteger>(time.subseconds().count() * 1000);
    return components;
}

// An NSDate counts seconds since 2001, which starts 978307200 seconds after 1970.
NSDate *Times::timestamp(Timestamp value) {
    return [NSDate dateWithTimeIntervalSinceReferenceDate:(static_cast<double>(value.time_since_epoch().count()) - 978307200000000.0) / 1000000.0];
}

NSTimeInterval Times::duration(std::chrono::nanoseconds value) {
    return static_cast<double>(value.count()) / 1000000000.0;
}

// Only the year, month and day count, so a time zone never moves the date.
std::chrono::year_month_day Times::date(NSDateComponents *value) {
    Values::require(value, [NSDateComponents class]);
    const auto inside = value.year >= 1 && value.year <= 9999 && value.month >= 1 && value.month <= 12 && value.day >= 1 && value.day <= 31;
    const std::chrono::year_month_day date(std::chrono::year(inside ? static_cast<int>(value.year) : 0), std::chrono::month(inside ? static_cast<unsigned>(value.month) : 0), std::chrono::day(inside ? static_cast<unsigned>(value.day) : 0));

    if (!date.ok()) {
        refuse("A date is outside the calendar");
    }

    return date;
}

// The hour is required. A missing minute, second or nanosecond counts as zero, and a finer nanosecond is floored to its microsecond.
std::chrono::microseconds Times::time(NSDateComponents *value) {
    Values::require(value, [NSDateComponents class]);

    if (value.hour == NSDateComponentUndefined) {
        refuse("A time has no hour");
    }

    const std::chrono::hours hour(component(value.hour, 23));
    const std::chrono::minutes minute(component(value.minute, 59));
    const std::chrono::seconds second(component(value.second, 59));
    const std::chrono::microseconds microsecond(component(value.nanosecond, 999999999) / 1000);
    return hour + minute + second + microsecond;
}

Times::Timestamp Times::timestamp(NSDate *value) {
    Values::require(value, [NSDate class]);
    return Timestamp(std::chrono::microseconds(count(value.timeIntervalSinceReferenceDate, 978307200, 1000000)));
}

std::chrono::nanoseconds Times::duration(NSTimeInterval value) {
    return std::chrono::nanoseconds(count(value, 0, 1000000000));
}

void Times::refuse(const char *message) {
    throw detail::Failure::make(Status::ConversionFailed, "", "conversion", message);
}

std::int64_t Times::component(NSInteger value, std::int64_t maximum) {
    if (value == NSDateComponentUndefined) {
        return 0;
    }

    if (value < 0 || value > maximum) {
        refuse("A time is outside the day");
    }

    return value;
}

// Counts whole seconds as integers and rounds only the fraction, so the nearest unit is exact far from zero.
std::int64_t Times::count(NSTimeInterval seconds, std::int64_t secondsBefore, std::int64_t unitsPerSecond) {
    // No unit fits this many seconds, and the comparison also refuses NaN and infinity.
    if (!(std::abs(seconds) < 1e13)) {
        refuse("A number of seconds is outside the range of its type");
    }

    const double whole = std::trunc(seconds);
    const auto fraction = static_cast<std::int64_t>(std::round((seconds - whole) * static_cast<double>(unitsPerSecond)));
    std::int64_t units = static_cast<std::int64_t>(whole) + secondsBefore;

    if (__builtin_mul_overflow(units, unitsPerSecond, &units) || __builtin_add_overflow(units, fraction, &units)) {
        refuse("A number of seconds is outside the range of its type");
    }

    return units;
}

}  // namespace polyglue::objc
