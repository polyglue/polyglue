#include "cpp-archive.hpp"
#include "cpp-canvas.hpp"

#include <memory>

std::shared_ptr<app::collections::Canvas> app::collections::Canvas::create() {
    return std::make_shared<CppCanvas>();
}

std::shared_ptr<app::collections::Archive> app::collections::Archive::shared() {
    static const auto instance = Archive::wrap(std::make_shared<CppArchive>());
    return instance;
}
