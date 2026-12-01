#include "cpp-keys.hpp"

#include <memory>

std::shared_ptr<app::keys::Keys> app::keys::Keys::create() {
    return std::make_shared<CppKeys>();
}
