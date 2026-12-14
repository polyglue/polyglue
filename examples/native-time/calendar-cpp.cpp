#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <vector>

#include "agenda.hpp"
#include "calendar-c.h"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using namespace std::chrono;

namespace agenda::check {

class Calendar final : public agenda::Calendar {
   public:
    year_month_day next(year_month_day day) override { return year_month_day{sys_days{day} + days{1}}; }
    polyglue::Timestamp shift(polyglue::Timestamp at, nanoseconds by) override { return at + duration_cast<microseconds>(by); }
    agenda::Event echo(agenda::Event event) override { return event; }

    agenda::Week reverse(agenda::Week week) override {
        std::reverse(week.days.begin(), week.days.end());
        std::reverse(week.stamps.begin(), week.stamps.end());
        std::reverse(week.gaps.begin(), week.gaps.end());
        return week;
    }

    std::vector<polyglue::Timestamp> later(std::vector<polyglue::Timestamp> stamps, nanoseconds by) override {
        for (auto& stamp : stamps) {
            stamp += duration_cast<microseconds>(by);
        }

        return stamps;
    }
};

}  // namespace agenda::check

using agenda::check::Calendar;

// Dates cross as epoch days, timestamps as UTC microseconds and durations as nanoseconds, with checked ranges.
int main() {
    polyglue::ServiceRegistry::set<agenda::Calendar>(std::make_shared<Calendar>());

    {
        const auto calendar = polyglue::ServiceRegistry::get<agenda::Calendar>();
        CHECK(calendar->next(2000y / February / 28) == 2000y / February / 29);
        CHECK(calendar->next(1900y / February / 28) == 1900y / March / 1);
        CHECK(calendar->next(1969y / December / 31) == 1970y / January / 1);
        CHECK(calendar->next(1y / January / 1) == 1y / January / 2);

        const polyglue::Timestamp before{microseconds{-1}};
        CHECK(calendar->shift(before, nanoseconds{2000}) == polyglue::Timestamp{microseconds{1}});

        const agenda::Event event{2024y / March / 10, polyglue::Timestamp{microseconds{std::numeric_limits<int64_t>::min()}}, nanoseconds{std::numeric_limits<int64_t>::max()}, std::nullopt};
        const auto copy = calendar->echo(event);
        CHECK(copy.day == event.day && copy.at == event.at && copy.length == event.length && !copy.reminder);

        // Lists of dates, timestamps and durations keep their order and every value, including the extremes and an empty list.
        const agenda::Week week{{1y / January / 1, 2000y / February / 29, 9999y / December / 31}, {polyglue::Timestamp{microseconds{std::numeric_limits<int64_t>::min()}}, polyglue::Timestamp{microseconds{0}}}, {nanoseconds{-5}, nanoseconds{std::numeric_limits<int64_t>::max()}}};
        const auto reversed = calendar->reverse(week);
        CHECK(reversed.days == (std::vector<year_month_day>{9999y / December / 31, 2000y / February / 29, 1y / January / 1}));
        CHECK(reversed.stamps.size() == 2 && reversed.stamps[0] == polyglue::Timestamp{microseconds{0}} && reversed.stamps[1] == week.stamps[0]);
        CHECK(reversed.gaps == (std::vector<nanoseconds>{nanoseconds{std::numeric_limits<int64_t>::max()}, nanoseconds{-5}}));
        CHECK(calendar->later({polyglue::Timestamp{microseconds{-1}}, polyglue::Timestamp{microseconds{10}}}, nanoseconds{2000}) == (std::vector<polyglue::Timestamp>{polyglue::Timestamp{microseconds{1}}, polyglue::Timestamp{microseconds{12}}}));
        CHECK(calendar->later({}, nanoseconds{1}).empty());

        try {
            (void)calendar->reverse(agenda::Week{{2023y / February / 29}, {}, {}});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ConversionFailed);
        }

        try {
            (void)calendar->next(2023y / February / 29);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ConversionFailed);
        }

        try {
            (void)calendar->next(10000y / January / 1);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }

        try {
            (void)calendar->next(9999y / December / 31);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidDescriptor);
        }
    }

    // The C ABI checks each value that reaches it, so C callers get the same validation as the generated proxy.
    CHECK(check_c_calendar_caller() == 0);

    polyglue::ServiceRegistry::clear<agenda::Calendar>();
    std::puts("Time passed");
}
