#include "cpp-hub.hpp"

std::shared_ptr<app::subscriptions::Hub> app::subscriptions::Hub::create() {
    return std::make_shared<CppHub>();
}
