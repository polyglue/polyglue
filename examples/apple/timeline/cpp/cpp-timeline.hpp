#ifndef TIMELINE_CPP_TIMELINE_HPP
#define TIMELINE_CPP_TIMELINE_HPP

#include "timeline.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace app::timeline {

// The timeline answers with every variant case and moves dates and instants with exact calendar and microsecond arithmetic.
class CppTimeline final : public Timeline {
   public:
    Reply lookup(int32_t id) override {
        switch (id) {
            case 1:
                return {Reply::Found{{"Ana", 31}}};
            case 2:
                return {Reply::Missing{"nobody"}};
            case 3:
                return {Reply::Count{-7}};
            default:
                return {Reply::Nothing{}};
        }
    }

    Signal toggle(Signal signal) override {
        if (std::holds_alternative<Signal::Level>(signal.value)) {
            const auto level = std::get<Signal::Level>(signal.value).value;
            return {Signal::Level{static_cast<uint8_t>(level + 1)}};
        }

        return std::holds_alternative<Signal::On>(signal.value) ? Signal{Signal::Off{}} : Signal{Signal::On{}};
    }

    Event echo(Event event) override {
        return event;
    }

    std::chrono::year_month_day next(std::chrono::year_month_day day) override {
        return std::chrono::year_month_day{std::chrono::sys_days{day} + std::chrono::days{1}};
    }

    polyglue::Timestamp shift(polyglue::Timestamp at, std::chrono::nanoseconds by) override {
        return at + std::chrono::duration_cast<std::chrono::microseconds>(by);
    }

    // The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
    polyglue::Uuid newest(std::set<polyglue::Uuid> ids, polyglue::Uuid id) override {
        ids.insert(id);
        return *ids.rbegin();
    }

    Agenda reverse(Agenda agenda) override {
        std::ranges::reverse(agenda.days);
        std::ranges::reverse(agenda.starts);
        std::ranges::reverse(agenda.lengths);
        std::ranges::reverse(agenda.ids);
        std::ranges::reverse(agenda.groups);
        std::ranges::reverse(agenda.tables);
        return agenda;
    }

    std::vector<Reply> history() override {
        return {lookup(1), lookup(2), lookup(3), lookup(4)};
    }

    std::optional<Reply> first(std::vector<Reply> replies) override {
        if (replies.empty()) {
            return std::nullopt;
        }

        return replies.front();
    }

    int32_t notify(std::shared_ptr<Attendee> attendee, Reply reply) override {
        const auto day = std::chrono::year_month_day{std::chrono::year{2024}, std::chrono::February, std::chrono::day{29}};
        return attendee->heard(std::move(reply), day);
    }

    Agenda consult(std::shared_ptr<Attendee> attendee, Agenda agenda) override {
        return attendee->plan(std::move(agenda));
    }
};

}  // namespace app::timeline

#endif
