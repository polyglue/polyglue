#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-scheduler.hpp"

std::shared_ptr<app::tasks::Scheduler> app::tasks::Scheduler::create() {
    return Scheduler::wrap(std::make_shared<CppScheduler>());
}

std::shared_ptr<app::tasks::Scheduler> app::tasks::Scheduler::shared() {
    static const auto instance = Scheduler::wrap(std::make_shared<CppScheduler>());
    return instance;
}

int32_t app::tasks::Scheduler::opened() {
    return CppScheduler::opened();
}

void app::tasks::Setup::install() {
    polyglue::ServiceRegistry::set<Scheduler>(std::make_shared<CppScheduler>());
}
