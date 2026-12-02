#include "cpp-desk.hpp"

std::shared_ptr<app::bookclub::Desk> app::bookclub::Desk::create() {
    return std::make_shared<CppDesk>();
}
