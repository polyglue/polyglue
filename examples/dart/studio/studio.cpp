#include "cpp-studio.hpp"

std::shared_ptr<app::studio::Studio> app::studio::Studio::create() {
    return std::make_shared<CppStudio>();
}

int32_t app::studio::Studio::live() {
    return CppStudio::live();
}
