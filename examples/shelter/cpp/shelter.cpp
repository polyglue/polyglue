#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-shelter.hpp"

std::shared_ptr<app::shelter::Shelter> app::shelter::Shelter::create() {
    return std::make_shared<CppShelter>();
}

std::int32_t app::shelter::Shelter::alive() {
    return CppShelter::alive();
}

void app::shelter::Setup::install() {
    polyglue::ServiceRegistry::set<Clinic>(std::make_shared<CppClinic>());
}
