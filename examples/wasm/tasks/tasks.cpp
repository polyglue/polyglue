#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <tasks/Alarm.hpp>
#include <tasks/Clock.hpp>
#include <tasks/Setup.hpp>

#include "cpp-post-office.hpp"

std::shared_ptr<app::tasks::PostOffice> app::tasks::PostOffice::create() {
    return std::make_shared<CppPostOffice>();
}

std::shared_ptr<app::tasks::PostOffice> app::tasks::PostOffice::shared() {
    static const auto instance = std::make_shared<CppPostOffice>();
    return instance;
}

int32_t app::tasks::PostOffice::opened() {
    return CppPostOffice::opened();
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
