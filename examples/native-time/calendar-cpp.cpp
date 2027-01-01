#include <agenda/Bell.hpp>
#include <agenda/Calendar.hpp>
#include <agenda/Event.hpp>
#include <agenda/Shift.hpp>
#include <agenda/Week.hpp>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <vector>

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
    sys_time<microseconds> shift(sys_time<microseconds> at, nanoseconds by) override { return at + duration_cast<microseconds>(by); }
    agenda::Event echo(agenda::Event event) override { return event; }

    agenda::Week reverse(agenda::Week week) override {
        std::reverse(week.days.begin(), week.days.end());
        std::reverse(week.stamps.begin(), week.stamps.end());
        std::reverse(week.gaps.begin(), week.gaps.end());
        return week;
    }

    microseconds move(microseconds at) override { return at + hours{1}; }
    nanoseconds move(nanoseconds by) override { return by * 2; }
    sys_time<microseconds> move(sys_time<microseconds> at) override { return at + days{1}; }

    // Each case becomes the next one, so a case that took the value of another would show.
    agenda::Bell swing(agenda::Bell bell) override {
        if (const auto* at = std::get_if<agenda::Bell::At>(&bell.value)) {
            return agenda::Bell{agenda::Bell::After{at->value}};
        }

        if (const auto* after = std::get_if<agenda::Bell::After>(&bell.value)) {
            return agenda::Bell{agenda::Bell::On{sys_time<microseconds>{duration_cast<microseconds>(after->value)}}};
        }

        return agenda::Bell{agenda::Bell::At{std::get<agenda::Bell::On>(bell.value).value.time_since_epoch() % days{1}}};
    }

    agenda::Shift work(agenda::Shift shift) override {
        std::reverse(shift.bells.begin(), shift.bells.end());
        return shift;
    }

    std::vector<sys_time<microseconds>> later(std::vector<sys_time<microseconds>> stamps, nanoseconds by) override {
        for (auto& stamp : stamps) {
            stamp += duration_cast<microseconds>(by);
        }

        return stamps;
    }
};

}  // namespace agenda::check

using agenda::check::Calendar;

// Dates, times, timestamps and durations are the chrono types of C++.
int main() {
    polyglue::ServiceRegistry::set<agenda::Calendar>(std::make_shared<Calendar>());

    {
        const auto calendar = polyglue::ServiceRegistry::get<agenda::Calendar>();
        CHECK(calendar->next(2000y / February / 28) == 2000y / February / 29);
        CHECK(calendar->next(1900y / February / 28) == 1900y / March / 1);
        CHECK(calendar->next(1969y / December / 31) == 1970y / January / 1);
        CHECK(calendar->next(1y / January / 1) == 1y / January / 2);

        const sys_time<microseconds> before{microseconds{-1}};
        CHECK(calendar->shift(before, nanoseconds{2000}) == sys_time<microseconds>{microseconds{1}});

        const agenda::Event event{2024y / March / 10, sys_time<microseconds>{microseconds{std::numeric_limits<int64_t>::min()}}, nanoseconds{std::numeric_limits<int64_t>::max()}, std::nullopt};
        const auto copy = calendar->echo(event);
        CHECK(copy.day == event.day && copy.at == event.at && copy.length == event.length && !copy.reminder);

        // Lists of dates, timestamps and durations keep their order and every value, including the extremes and an empty list.
        const agenda::Week week{{1y / January / 1, 2000y / February / 29, 9999y / December / 31}, {sys_time<microseconds>{microseconds{std::numeric_limits<int64_t>::min()}}, sys_time<microseconds>{microseconds{0}}}, {nanoseconds{-5}, nanoseconds{std::numeric_limits<int64_t>::max()}}};
        const auto reversed = calendar->reverse(week);
        CHECK(reversed.days == (std::vector<year_month_day>{9999y / December / 31, 2000y / February / 29, 1y / January / 1}));
        CHECK(reversed.stamps.size() == 2 && reversed.stamps[0] == sys_time<microseconds>{microseconds{0}} && reversed.stamps[1] == week.stamps[0]);
        CHECK(reversed.gaps == (std::vector<nanoseconds>{nanoseconds{std::numeric_limits<int64_t>::max()}, nanoseconds{-5}}));
        CHECK(calendar->later({sys_time<microseconds>{microseconds{-1}}, sys_time<microseconds>{microseconds{10}}}, nanoseconds{2000}) == (std::vector<sys_time<microseconds>>{sys_time<microseconds>{microseconds{1}}, sys_time<microseconds>{microseconds{12}}}));
        CHECK(calendar->later({}, nanoseconds{1}).empty());

        // A time counts from midnight. An overload and a variant case take a time and a duration apart, because one counts microseconds and the other nanoseconds.
        CHECK(calendar->move(microseconds{hours{9}}) == hours{10});
        CHECK(calendar->move(nanoseconds{21}) == nanoseconds{42});
        CHECK(calendar->move(before) == sys_time<microseconds>{days{1} - microseconds{1}});
        const auto after = calendar->swing(agenda::Bell{agenda::Bell::At{hours{9} + microseconds{7}}});
        const auto on = calendar->swing(after);
        CHECK(after == agenda::Bell{agenda::Bell::After{hours{9} + microseconds{7}}});
        CHECK(on == agenda::Bell{agenda::Bell::On{sys_time<microseconds>{hours{9} + microseconds{7}}}});
        CHECK(calendar->swing(on) == agenda::Bell{agenda::Bell::At{hours{9} + microseconds{7}}});

        const microseconds last = hours{24} - microseconds{1};
        agenda::Shift shift;
        shift.pause = last;
        shift.bells = {microseconds{0}, last};
        const auto worked = calendar->work(shift);
        CHECK(worked.start == hours{9} + minutes{30} && worked.pause == last && worked.bells == (std::vector<microseconds>{last, microseconds{0}}));
    }

    // C gives dates and times as numbers, so the C API checks the range of each one in both directions.
    CHECK(check_c_calendar_caller() == 0);

    polyglue::ServiceRegistry::clear<agenda::Calendar>();
    std::puts("Time passed");
}
