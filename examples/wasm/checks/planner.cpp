#include "cpp-planner.hpp"

#include <chrono>
#include <memory>
#include <stdexcept>
#include <variant>

namespace app::checks {

// C++ checks a planner implemented in another language: dates, timestamps, durations and variants cross in both directions, including negative instants and a planner inside a variant.
class PlannerVerification {
   public:
    static int32_t run(const std::shared_ptr<Planner>& other) {
        const auto leap = std::chrono::year_month_day{std::chrono::year{2000}, std::chrono::month{2}, std::chrono::day{29}};
        const auto before = ::polyglue::Timestamp{std::chrono::microseconds{-1}};
        const auto event = Event{"launch", leap, before, std::chrono::nanoseconds{-3}, Shape{Shape::Label{"go"}}, std::nullopt};
        const auto next = other->next(event);
        const auto shifted = other->shift(leap, before, std::chrono::nanoseconds{1500});
        const auto grown = other->grow(Shape{Shape::Point{}});
        const auto kept = other->keep(Holder{Holder::Owner{std::make_shared<CppPlanner>()}});
        const auto empty = other->keep(Holder{Holder::Empty{}});

        if (next.title != "launch" || next.day != std::chrono::year_month_day{std::chrono::year{2000}, std::chrono::month{3}, std::chrono::day{1}} || next.at.time_since_epoch().count() != 0 || next.length.count() != -6) {
            throw std::runtime_error("next event differs");
        }

        const auto* label = std::get_if<Shape::Label>(&next.shape.value);

        if (label == nullptr || label->value != "go!" || !next.previous.has_value() || !std::holds_alternative<Shape::Label>(next.previous->value)) {
            throw std::runtime_error("next shapes differ");
        }

        if (shifted.time_since_epoch().count() != 951782400000000) {
            throw std::runtime_error("shift differs");
        }

        const auto* circle = std::get_if<Shape::Circle>(&grown.value);

        if (circle == nullptr || circle->value != 1.0) {
            throw std::runtime_error("grown shape differs");
        }

        const auto* owner = std::get_if<Holder::Owner>(&kept.value);

        if (owner == nullptr || owner->value == nullptr || !std::holds_alternative<Shape::Circle>(owner->value->grow(Shape{Shape::Point{}}).value) || !std::holds_alternative<Holder::Empty>(empty.value)) {
            throw std::runtime_error("a planner inside a variant differs");
        }

        return 5;
    }
};

}  // namespace app::checks

std::shared_ptr<app::checks::Planner> app::checks::Planner::create() {
    return std::make_shared<CppPlanner>();
}

int32_t app::checks::Planner::verify(std::shared_ptr<Planner> other) {
    return PlannerVerification::run(other);
}
