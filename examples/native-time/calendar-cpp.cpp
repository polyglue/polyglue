#include "polyglue-native.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

using namespace std::chrono;

class Calendar final : public agenda::Calendar {
   public:
    year_month_day next(year_month_day day) override { return year_month_day{sys_days{day} + days{1}}; }
    polyglue::Timestamp shift(polyglue::Timestamp at, nanoseconds by) override { return at + duration_cast<microseconds>(by); }
    agenda::Event echo(agenda::Event event) override { return event; }
};

}  // namespace

// Dates cross as epoch days, timestamps as UTC microseconds and durations as nanoseconds, with checked ranges.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::unique_ptr<agenda::Calendar>(std::make_unique<Calendar>());
    CHECK(agenda::Calendar::bind(context, implementation, &owner) == PG_OK);

    {
        const auto calendar = agenda::Calendar::connect(owner);
        CHECK(calendar->next(2000y / February / 28) == 2000y / February / 29);
        CHECK(calendar->next(1900y / February / 28) == 1900y / March / 1);
        CHECK(calendar->next(1969y / December / 31) == 1970y / January / 1);
        CHECK(calendar->next(1y / January / 1) == 1y / January / 2);

        const polyglue::Timestamp before{microseconds{-1}};
        CHECK(calendar->shift(before, nanoseconds{2000}) == polyglue::Timestamp{microseconds{1}});

        const agenda::Event event{2024y / March / 10, polyglue::Timestamp{microseconds{std::numeric_limits<int64_t>::min()}}, nanoseconds{std::numeric_limits<int64_t>::max()}, std::nullopt};
        const auto copy = calendar->echo(event);
        CHECK(copy.day == event.day && copy.at == event.at && copy.length == event.length && !copy.reminder);

        try {
            (void)calendar->next(2023y / February / 29);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_CONVERSION_FAILED);
        }

        try {
            (void)calendar->next(10000y / January / 1);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_ARGUMENT);
        }

        try {
            (void)calendar->next(9999y / December / 31);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_DESCRIPTOR);
        }
    }

    pg_date result = 0;
    CHECK(pg_agenda_call_calendar_next(owner, PG_DATE_MAX + 1, &result) == PG_INVALID_ARGUMENT);
    CHECK(pg_agenda_call_calendar_next(owner, PG_DATE_MIN, &result) == PG_OK && result == PG_DATE_MIN + 1);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("Time passed");
}
