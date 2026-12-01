#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-keeper.hpp"
#include "cpp-timer.hpp"

std::shared_ptr<app::advanced::Keeper> app::advanced::Keeper::create() {
    return std::make_shared<fixture::CppKeeper>();
}

void app::advanced::Keeper::installTimer() {
    polyglue::ServiceRegistry::set<Timer>(std::make_shared<fixture::CppTimer>());
}
