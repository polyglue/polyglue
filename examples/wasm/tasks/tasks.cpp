#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>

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

int64_t app::tasks::Setup::readClock() {
    return polyglue::ServiceRegistry::get<Clock>()->now();
}

std::string app::tasks::Setup::alarmFailure() {
    try {
        return polyglue::ServiceRegistry::get<Alarm>()->ring();
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}
