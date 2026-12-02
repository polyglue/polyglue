#include <memory>
#include <polyglue/service-registry.hpp>
#include <utility>

#include "cpp-store.hpp"
#include "cpp-studio.hpp"

std::shared_ptr<atelier::Studio> atelier::Studio::create(std::string prefix) {
    return std::make_shared<CppStudio>(std::move(prefix));
}

void atelier::Studio::install() {
    polyglue::ServiceRegistry::set<Store>(std::make_shared<CppStore>());
}

// C++ reads whatever store the shared slot holds, a C++ or a Python implementation.
int64_t atelier::Studio::total(std::string key) {
    return polyglue::ServiceRegistry::get<Store>()->find(std::move(key)).value_or(-1);
}

int32_t atelier::Studio::alive() {
    return CppStudio::alive();
}
