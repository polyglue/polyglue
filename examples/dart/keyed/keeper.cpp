#include "cpp-keeper.hpp"

std::shared_ptr<app::keyed::Keeper> app::keyed::Keeper::create() {
    return std::make_shared<CppKeeper>();
}
