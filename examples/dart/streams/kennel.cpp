#include <memory>

#include "cpp-kennel.hpp"
#include "cpp-trainer.hpp"

std::shared_ptr<kennel::Kennel> kennel::Kennel::create() {
    return std::make_shared<CppKennel>();
}

std::int32_t kennel::Kennel::walking() {
    return CppKennel::walking();
}

std::shared_ptr<kennel::Trainer> kennel::Trainer::create() {
    return Trainer::wrap(std::make_shared<CppTrainer>());
}
