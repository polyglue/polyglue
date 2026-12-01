#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/service-registry.hpp>

#include "polyglue-native.hpp"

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
    polyglue_token owner{};
    CHECK(polyglue_service_get(polyglue_agenda_interface_calendar_service_key(), &owner) == POLYGLUE_OK);
    polyglue_date result = 0;
    CHECK(polyglue_agenda_call_calendar_next(owner, POLYGLUE_DATE_MAX + 1, &result, nullptr) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_agenda_call_calendar_next(owner, POLYGLUE_DATE_MIN, &result, nullptr) == POLYGLUE_OK && result == POLYGLUE_DATE_MIN + 1);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    polyglue::ServiceRegistry::clear<agenda::Calendar>();
    std::puts("Time passed");
}
