#include "cpp-pantry.hpp"

std::shared_ptr<app::keyed::Pantry> app::keyed::Pantry::create() {
    return std::make_shared<CppPantry>();
}
