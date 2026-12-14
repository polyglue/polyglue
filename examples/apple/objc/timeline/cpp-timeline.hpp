#pragma once

#include "objc-timeline.hpp"

#include <set>

namespace objc_timeline::fixture {

// The C++ timeline that Objective-C creates through Timeline.create().
class CppTimeline final : public Timeline {
   public:
    Entry echo(Entry entry) override;
    Flag flip(Flag flag) override;
    std::optional<Entry> maybe(std::optional<Entry> entry) override;
    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override;
    ::polyglue::Timestamp shift(::polyglue::Timestamp at, std::chrono::nanoseconds by) override;
    std::chrono::nanoseconds span(::polyglue::Timestamp from, ::polyglue::Timestamp to) override;
    ::polyglue::Uuid newest(std::set<::polyglue::Uuid> ids, ::polyglue::Uuid latest) override;
    Event describe(Event event) override;
    Entry visit(std::shared_ptr<Guest> guest, Event event) override;
    Agenda reverse(Agenda agenda) override;
    Agenda consult(std::shared_ptr<Guest> guest, Agenda agenda) override;
};

}  // namespace objc_timeline::fixture
