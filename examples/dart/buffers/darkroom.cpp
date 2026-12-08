#include <memory>

#include "cpp-darkroom.hpp"

std::shared_ptr<darkroom::Darkroom> darkroom::Darkroom::create() {
    return std::make_shared<CppDarkroom>();
}
