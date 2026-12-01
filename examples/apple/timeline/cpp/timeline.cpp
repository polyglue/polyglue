#include "cpp-scheduler.hpp"
#include "cpp-timeline.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

std::shared_ptr<app::timeline::Timeline> app::timeline::Timeline::create() {
    return std::make_shared<CppTimeline>();
}

void app::timeline::Timeline::installScheduler() {
    polyglue::ServiceRegistry::set<Scheduler>(std::make_shared<CppScheduler>());
}
