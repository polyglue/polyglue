#include "cpp-planner.hpp"
#include "cpp-timeline.hpp"

#include <memory>

std::shared_ptr<app::timeline::Timeline> app::timeline::Timeline::create() {
    return std::make_shared<CppTimeline>();
}

std::shared_ptr<app::timeline::Planner> app::timeline::Planner::shared() {
    static const auto instance = Planner::wrap(std::make_shared<CppPlanner>());
    return instance;
}
