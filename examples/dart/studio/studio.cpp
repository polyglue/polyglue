#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <studio/Frame.hpp>
#include <studio/Palette.hpp>
#include <studio/Studio.hpp>

#include "cpp-studio.hpp"

std::shared_ptr<app::studio::Studio> app::studio::Studio::create() {
    return std::make_shared<CppStudio>();
}

int32_t app::studio::Studio::live() {
    return CppStudio::live();
}

int32_t app::studio::Studio::paletteCreated() {
    return polyglue::ServiceRegistry::get<Palette>()->created();
}

std::shared_ptr<app::studio::Palette> app::studio::Studio::palette() {
    return polyglue::ServiceRegistry::get<Palette>();
}

std::string app::studio::Studio::frameFailure() {
    try {
        return polyglue::ServiceRegistry::get<Frame>()->hang();
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}
