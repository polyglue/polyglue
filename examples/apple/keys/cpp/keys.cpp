#include "cpp-keys.hpp"

#include <memory>

std::shared_ptr<app::keys::Pantry> app::keys::Pantry::create() {
    return std::make_shared<CppPantry>();
}
