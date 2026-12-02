#include "cpp-courier.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

std::shared_ptr<app::courier::Courier> app::courier::Courier::create() {
    return Courier::wrap(std::make_shared<CppCourier>());
}

std::shared_ptr<app::courier::Courier> app::courier::Courier::shared() {
    static const auto instance = Courier::wrap(std::make_shared<CppCourier>());
    return instance;
}

int32_t app::courier::Courier::opened() {
    return CppCourier::opened();
}

void app::courier::Setup::install() {
    polyglue::ServiceRegistry::set<Courier>(std::make_shared<CppCourier>());
}
