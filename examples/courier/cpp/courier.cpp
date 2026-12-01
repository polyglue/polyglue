#include "cpp-courier.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

void app::courier::Setup::install() {
    polyglue::ServiceRegistry::set<Courier>(std::make_shared<CppCourier>());
}
