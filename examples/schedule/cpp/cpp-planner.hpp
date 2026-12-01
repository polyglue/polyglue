#ifndef SCHEDULE_CPP_PLANNER_HPP
#define SCHEDULE_CPP_PLANNER_HPP

#include <polyglue-native.hpp>

#include <chrono>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>

namespace app::schedule {

class CppPlanner final : public Planner {
   public:
    Slot echo(Slot slot) override {
        return slot;
    }

    std::optional<Slot> maybe(std::optional<Slot> slot) override {
        return slot;
    }

    // Each case is described with its payload, so the caller sees C++ decoded the active case and its value.
    std::string describe(Slot slot) override {
        if (std::holds_alternative<Slot::Free>(slot.value)) {
            return "free";
        }

        if (const auto* busy = std::get_if<Slot::Busy>(&slot.value)) {
            return "busy:" + busy->value;
        }

        if (const auto* booked = std::get_if<Slot::Booked>(&slot.value)) {
            const auto days = std::chrono::sys_days(booked->value.day).time_since_epoch().count();
            return "booked:" + booked->value.title + ":" + std::to_string(days) + ":" + std::to_string(booked->value.start.time_since_epoch().count()) + ":" + std::to_string(booked->value.length.count());
        }

        return "bell";
    }

    // A reminder carried in a variant is called back from C++ with the instant it receives.
    int32_t ring(Slot slot, polyglue::Timestamp at) override {
        const auto* bell = std::get_if<Slot::Bell>(&slot.value);

        if (bell == nullptr) {
            return -1;
        }

        return bell->value->remind(at);
    }

    std::string ask(std::shared_ptr<SlotSource> source) override {
        return describe(source->slot());
    }

    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override {
        return std::chrono::year_month_day(std::chrono::sys_days(day) + std::chrono::days(1));
    }

    polyglue::Timestamp later(polyglue::Timestamp at, std::chrono::nanoseconds by) override {
        return at + std::chrono::duration_cast<std::chrono::microseconds>(by);
    }

    // The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
    polyglue::Uuid newest(std::set<polyglue::Uuid> ids, polyglue::Uuid latest) override {
        ids.insert(latest);
        return *ids.rbegin();
    }

    std::chrono::nanoseconds span(polyglue::Timestamp from, polyglue::Timestamp to) override {
        return to - from;
    }

    Meeting meeting(std::string title, std::chrono::year_month_day day) override {
        const auto start = polyglue::Timestamp(std::chrono::sys_days(day).time_since_epoch()) + std::chrono::hours(9);
        return Meeting{std::move(title), day, start, std::chrono::minutes(30)};
    }
};

}  // namespace app::schedule

#endif
