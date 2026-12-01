#include "cpp-desk.hpp"

std::shared_ptr<app::library::Desk> app::library::Desk::create() {
    return std::make_shared<CppDesk>();
}
