#include "cpp-courier.hpp"

#include <memory>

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
