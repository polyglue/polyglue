#include "cpp-scheduler.hpp"
#include "cpp-timeline.hpp"

#include <memory>

std::shared_ptr<app::timeline::Timeline> app::timeline::Timeline::create() {
    return std::make_shared<CppTimeline>();
}

std::shared_ptr<app::timeline::Scheduler> app::timeline::Scheduler::shared() {
    static const auto instance = Scheduler::wrap(std::make_shared<CppScheduler>());
    return instance;
}
