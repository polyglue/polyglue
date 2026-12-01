#include "cpp-planner.hpp"

std::shared_ptr<app::schedule::Planner> app::schedule::Planner::create() {
    return std::make_shared<CppPlanner>();
}
