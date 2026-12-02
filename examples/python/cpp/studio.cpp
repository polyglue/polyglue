#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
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

// C++ reaches the Python printer before Python ever uses it, so the first call creates it.
std::string atelier::Studio::printed(std::string text) {
    return polyglue::ServiceRegistry::get<Printer>()->label(std::move(text));
}

// The engraver's class is missing, so C++ reports the message of the failed creation.
std::string atelier::Studio::engraving() {
    try {
        return polyglue::ServiceRegistry::get<Engraver>()->engrave("ring");
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}

int32_t atelier::Studio::alive() {
    return CppStudio::alive();
}
