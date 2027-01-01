#include <memory>

#include "cpp-pedometer.hpp"

std::shared_ptr<pedometer::Pedometer> pedometer::Pedometer::create() {
    return std::make_shared<CppPedometer>();
}
