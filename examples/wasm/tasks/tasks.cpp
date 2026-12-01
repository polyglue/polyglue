#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-scheduler.hpp"

void app::tasks::Setup::install() {
    polyglue::ServiceRegistry::set<Scheduler>(std::make_shared<CppScheduler>());
}
