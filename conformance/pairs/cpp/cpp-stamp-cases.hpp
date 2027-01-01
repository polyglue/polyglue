#ifndef CONFORMANCE_PAIRS_CPP_STAMP_CASES_HPP
#define CONFORMANCE_PAIRS_CPP_STAMP_CASES_HPP

#include <chrono>
#include <pairs/Access.hpp>
#include <pairs/Badge.hpp>
#include <pairs/Level.hpp>

#include "cpp-cases.hpp"

namespace conformance::pairs {

// The dates, times, identifiers, enums and flags of C++.
class CppStampCases {
   public:
    static CppCases::Table<std::chrono::year_month_day> dates() {
        using namespace std::chrono_literals;
        return {{"time-uuid.date.calendar", 2024y / 2 / 29}, {"time-uuid.date.timezone-independence", 9999y / 12 / 31}};
    }

    static CppCases::Table<std::chrono::microseconds> times() {
        using namespace std::chrono_literals;
        return {{"time-uuid.time.time-of-day", 9h + 30min}, {"time-uuid.time.end-of-day", 24h - 1us}};
    }

    static CppCases::Table<std::chrono::sys_time<std::chrono::microseconds>> timestamps() {
        using namespace std::chrono_literals;
        const std::chrono::sys_time<std::chrono::microseconds> instant = std::chrono::sys_days{2001y / 9 / 9} + 1h + 46min + 40s;
        return {{"time-uuid.timestamp.utc-instant", instant}, {"time-uuid.timestamp.precision", std::chrono::sys_time<std::chrono::microseconds>{-1ms}}};
    }

    static CppCases::Table<std::chrono::nanoseconds> durations() {
        using namespace std::chrono_literals;
        return {{"time-uuid.duration.precision", 48h + 1us}, {"time-uuid.duration.negative", -1500ms - 1us}};
    }

    static CppCases::Table<polyglue::Uuid> uuids() {
        return {{"", polyglue::Uuid::parse("ffeeddcc-bbaa-4988-8766-554433221100").value()}, {"time-uuid.uuid.canonical-bytes", polyglue::Uuid::parse("00112233-4455-4677-8899-aabbccddeeff").value()}};
    }

    static CppCases::Table<Level> levels() {
        return {{"", Level::Low}, {"", Level::Middle}, {"named-types.enum.members", Level::High}};
    }

    static CppCases::Table<Access> accesses() {
        return {{"", Access{}}, {"", Access::Back}, {"named-types.flags.combined", Access::Front | Access::Roof}};
    }

    static CppCases::Table<Badge> badges() {
        return {{"", Badge{Level::Low, Access::Front | Access::Roof}}, {"", Badge{Level::High, Access{}}}};
    }

    static std::chrono::year_month_day distantDate() {
        return std::chrono::year{10000} / 1 / 1;
    }

    static Level unknownLevel() {
        return static_cast<Level>(99);
    }
};

}  // namespace conformance::pairs

#endif
