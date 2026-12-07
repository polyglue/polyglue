#include <memory>

#include "cpp-refuge.hpp"

std::shared_ptr<refuge::Refuge> refuge::Refuge::create() {
    return std::make_shared<CppRefuge>();
}
