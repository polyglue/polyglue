#ifndef CONFORMANCE_PAIRS_CPP_STAMP_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_STAMP_PARTNER_HPP

#include <pairs/Access.hpp>
#include <pairs/Badge.hpp>
#include <pairs/Level.hpp>
#include <pairs/StampPartner.hpp>
#include <vector>

#include "cpp-stamp-cases.hpp"

namespace conformance::pairs {

// The partner that C++ implements for dates, times, identifiers, enums and flags.
class CppStampPartner final : public StampPartner {
   public:
    std::chrono::year_month_day nextDate(std::chrono::year_month_day value) override { return CppCases::follow(CppStampCases::dates(), value); }
    std::chrono::microseconds nextTime(std::chrono::microseconds value) override { return CppCases::follow(CppStampCases::times(), value); }
    std::chrono::sys_time<std::chrono::microseconds> nextTimestamp(std::chrono::sys_time<std::chrono::microseconds> value) override { return CppCases::follow(CppStampCases::timestamps(), value); }
    std::chrono::nanoseconds nextDuration(std::chrono::nanoseconds value) override { return CppCases::follow(CppStampCases::durations(), value); }
    polyglue::Uuid nextUuid(polyglue::Uuid value) override { return CppCases::follow(CppStampCases::uuids(), value); }
    Level nextLevel(Level value) override { return CppCases::follow(CppStampCases::levels(), value); }
    Access nextAccess(Access value) override { return CppCases::follow(CppStampCases::accesses(), value); }
    Badge nextBadge(Badge value) override { return CppCases::follow(CppStampCases::badges(), value); }
    std::vector<Badge> reversedBadges(std::vector<Badge> value) override { return {value.rbegin(), value.rend()}; }

    std::chrono::year_month_day echoDate(std::chrono::year_month_day value) override { return value; }
    std::chrono::microseconds echoTime(std::chrono::microseconds value) override { return value; }
    std::chrono::sys_time<std::chrono::microseconds> echoTimestamp(std::chrono::sys_time<std::chrono::microseconds> value) override { return value; }
    std::chrono::nanoseconds echoDuration(std::chrono::nanoseconds value) override { return value; }
    polyglue::Uuid echoUuid(polyglue::Uuid value) override { return value; }
    Level echoLevel(Level value) override { return value; }
    Access echoAccess(Access value) override { return value; }

    std::chrono::year_month_day distantDate() override { return CppStampCases::distantDate(); }
    Level unknownLevel() override { return CppStampCases::unknownLevel(); }
    Access unknownAccess() override { return Access::fromBits(4); }
};

}  // namespace conformance::pairs

#endif
