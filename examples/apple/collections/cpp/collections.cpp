#include "cpp-archive.hpp"
#include "cpp-canvas.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

std::shared_ptr<app::collections::Canvas> app::collections::Canvas::create() {
    return std::make_shared<CppCanvas>();
}

void app::collections::Canvas::installArchive() {
    polyglue::ServiceRegistry::set<Archive>(std::make_shared<CppArchive>());
}
