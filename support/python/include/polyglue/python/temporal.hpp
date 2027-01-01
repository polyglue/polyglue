#ifndef POLYGLUE_PYTHON_TEMPORAL_HPP
#define POLYGLUE_PYTHON_TEMPORAL_HPP

#include <Python.h>
#include <datetime.h>

#include <chrono>
#include <cstdint>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// Dates, times, instants and durations as the classes of the datetime module, which hold microseconds.
class Temporal {
   public:
    static Ref date(std::chrono::year_month_day value) {
        require(value.ok() && value.year() >= firstYear && value.year() <= lastYear);
        return Raised::require(api().Date_FromDate(static_cast<int>(value.year()), static_cast<int>(static_cast<unsigned>(value.month())), static_cast<int>(static_cast<unsigned>(value.day())), api().DateType));
    }

    static std::chrono::year_month_day date(PyObject* value) {
        if (PyObject_TypeCheck(value, api().DateType) == 0 || PyObject_TypeCheck(value, api().DateTimeType) != 0) {
            Raised::mismatch("date", value);
        }

        return std::chrono::year(PyDateTime_GET_YEAR(value)) / PyDateTime_GET_MONTH(value) / PyDateTime_GET_DAY(value);
    }

    static Ref time(std::chrono::microseconds value) {
        require(value.count() >= 0 && value < std::chrono::days(1));
        const std::chrono::hh_mm_ss parts(value);
        return Raised::require(api().Time_FromTime(static_cast<int>(parts.hours().count()), static_cast<int>(parts.minutes().count()), static_cast<int>(parts.seconds().count()), static_cast<int>(parts.subseconds().count()), Py_None, api().TimeType));
    }

    // A time with a time zone is not a plain time of day.
    static std::chrono::microseconds time(PyObject* value) {
        if (PyObject_TypeCheck(value, api().TimeType) == 0 || PyDateTime_TIME_GET_TZINFO(value) != Py_None) {
            Raised::mismatch("time without a time zone", value);
        }

        return std::chrono::hours(PyDateTime_TIME_GET_HOUR(value)) + std::chrono::minutes(PyDateTime_TIME_GET_MINUTE(value)) + std::chrono::seconds(PyDateTime_TIME_GET_SECOND(value)) + std::chrono::microseconds(PyDateTime_TIME_GET_MICROSECOND(value));
    }

    static Ref timestamp(std::chrono::sys_time<std::chrono::microseconds> value) {
        const auto start = std::chrono::floor<std::chrono::days>(value);
        const std::chrono::year_month_day day(start);
        require(start >= std::chrono::sys_days(firstYear / 1 / 1) && start <= std::chrono::sys_days(lastYear / 12 / 31));
        const std::chrono::hh_mm_ss parts(value - start);
        return instant(day, static_cast<int>(parts.hours().count()), static_cast<int>(parts.minutes().count()), static_cast<int>(parts.seconds().count()), static_cast<int>(parts.subseconds().count()));
    }

    static std::chrono::sys_time<std::chrono::microseconds> timestamp(PyObject* value) {
        if (PyObject_TypeCheck(value, api().DateTimeType) == 0) {
            Raised::mismatch("datetime with a time zone", value);
        }

        const auto offset = Raised::require(PyObject_CallMethod(value, "utcoffset", nullptr));

        if (offset.get() == Py_None) {
            Raised::mismatch("datetime with a time zone", value);
        }

        const auto epoch = instant(std::chrono::year(1970) / 1 / 1, 0, 0, 0, 0);
        const auto elapsed = Raised::require(PyNumber_Subtract(value, epoch.get()));
        return std::chrono::sys_time<std::chrono::microseconds>(delta(elapsed.get()));
    }

    // A part below a microsecond is floored.
    static Ref duration(std::chrono::nanoseconds value) {
        const auto microseconds = std::chrono::floor<std::chrono::microseconds>(value);
        const auto days = std::chrono::floor<std::chrono::days>(microseconds);
        const auto seconds = std::chrono::floor<std::chrono::seconds>(microseconds - days);
        return Raised::require(api().Delta_FromDelta(days.count(), static_cast<int>(seconds.count()), static_cast<int>((microseconds - days - seconds).count()), 1, api().DeltaType));
    }

    // A timedelta reaches further than the 292 years of a duration.
    static std::chrono::nanoseconds duration(PyObject* value) {
        if (PyObject_TypeCheck(value, api().DeltaType) == 0) {
            Raised::mismatch("timedelta", value);
        }

        const std::chrono::days days(PyDateTime_DELTA_GET_DAYS(value));
        require(days <= maximumDays && days >= -maximumDays);
        const auto microseconds = delta(value);
        require(microseconds <= std::chrono::floor<std::chrono::microseconds>(std::chrono::nanoseconds::max()) && microseconds >= std::chrono::ceil<std::chrono::microseconds>(std::chrono::nanoseconds::min()));
        return microseconds;
    }

   private:
    static const PyDateTime_CAPI& api() {
        if (storedApi == nullptr) {
            storedApi = static_cast<const PyDateTime_CAPI*>(PyCapsule_Import(PyDateTime_CAPSULE_NAME, 0));
            Raised::check(storedApi != nullptr);
        }

        return *storedApi;
    }

    static void require(bool condition) {
        if (!condition) {
            throw RuntimeError(Status::InvalidArgument);
        }
    }

    static Ref instant(std::chrono::year_month_day day, int hour, int minute, int second, int microsecond) {
        return Raised::require(api().DateTime_FromDateAndTime(static_cast<int>(day.year()), static_cast<int>(static_cast<unsigned>(day.month())), static_cast<int>(static_cast<unsigned>(day.day())), hour, minute, second, microsecond, api().TimeZone_UTC, api().DateTimeType));
    }

    static std::chrono::microseconds delta(PyObject* value) { return std::chrono::days(PyDateTime_DELTA_GET_DAYS(value)) + std::chrono::seconds(PyDateTime_DELTA_GET_SECONDS(value)) + std::chrono::microseconds(PyDateTime_DELTA_GET_MICROSECONDS(value)); }

    // The years that the datetime module has.
    static constexpr std::chrono::year firstYear{1};
    static constexpr std::chrono::year lastYear{9999};
    static constexpr std::chrono::days maximumDays{106752};
    static inline const PyDateTime_CAPI* storedApi = nullptr;
};

}  // namespace polyglue::python

#endif
