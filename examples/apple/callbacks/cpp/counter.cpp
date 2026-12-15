#include <memory>

#include "cpp-counter.hpp"

std::shared_ptr<app::callbacks::Counter> app::callbacks::Counter::create() {
    return Counter::wrap(std::make_shared<app::callbacks::example::CppCounter>());
}
