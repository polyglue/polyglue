#include <memory>

#include "cpp-darkroom.hpp"
#include "cpp-keeper.hpp"
#include "cpp-timer.hpp"

std::shared_ptr<app::advanced::Keeper> app::advanced::Keeper::create() {
    return std::make_shared<fixture::CppKeeper>();
}

std::shared_ptr<app::advanced::Darkroom> app::advanced::Darkroom::create() {
    return std::make_shared<fixture::CppDarkroom>();
}

std::shared_ptr<app::advanced::Timer> app::advanced::Timer::shared() {
    static const auto instance = Timer::wrap(std::make_shared<fixture::CppTimer>());
    return instance;
}
