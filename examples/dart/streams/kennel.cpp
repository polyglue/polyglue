#include <memory>

#include "cpp-kennel.hpp"

std::shared_ptr<kennel::Kennel> kennel::Kennel::create() {
    return std::make_shared<CppKennel>();
}

std::int32_t kennel::Kennel::walking() {
    return CppKennel::walking();
}
