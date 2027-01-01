#ifndef CHECKS_CPP_PLANNER_HPP
#define CHECKS_CPP_PLANNER_HPP

#include <checks/Agenda.hpp>
#include <checks/Event.hpp>
#include <checks/Failure.hpp>
#include <checks/Holder.hpp>
#include <checks/Planner.hpp>
#include <checks/Shape.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <variant>

namespace app::checks {

class CppPlanner final : public Planner {
   public:
    // The next event is one day and one millisecond later, lasts twice as long and grows its shape, keeping the old shape as the previous one.
    Event next(Event event) override {
        const auto day = std::chrono::year_month_day{std::chrono::sys_days{event.day} + std::chrono::days{1}};
        const auto previous = event.shape;
        return Event{event.title, day, event.at + std::chrono::milliseconds{1}, event.length * 2, grow(previous), previous};
    }

    std::chrono::sys_time<std::chrono::microseconds> shift(std::chrono::year_month_day day, std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds length) override {
        const auto offset = std::chrono::sys_days{day}.time_since_epoch();
        return at + std::chrono::duration_cast<std::chrono::microseconds>(offset) + std::chrono::floor<std::chrono::microseconds>(length);
    }

    Shape grow(Shape shape) override {
        if (const auto* circle = std::get_if<Shape::Circle>(&shape.value)) {
            return Shape{Shape::Circle{circle->value * 2}};
        }

        if (const auto* label = std::get_if<Shape::Label>(&shape.value)) {
            return Shape{Shape::Label{label->value + "!"}};
        }

        if (const auto* badge = std::get_if<Shape::Badge>(&shape.value)) {
            return Shape{Shape::Badge{Failure{badge->value.code + 1, badge->value.detail}}};
        }

        return Shape{Shape::Circle{1.0}};
    }

    Holder keep(Holder holder) override {
        return holder;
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
};

}  // namespace app::checks

#endif
