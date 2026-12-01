#include "cpp-clock.hpp"
#include "cpp-post-office.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

void app::mailbox::Setup::install() {
    polyglue::ServiceRegistry::set<PostOffice>(std::make_shared<CppPostOffice>());
}

std::shared_ptr<app::mailbox::Clock> app::mailbox::Clock::system() {
    return std::make_shared<CppClock>();
}
