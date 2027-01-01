#include "cpp-kitchen.hpp"

std::shared_ptr<app::kitchen::Kitchen> app::kitchen::Kitchen::create() {
    return std::make_shared<CppKitchen>();
}
