#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-shelter.hpp"

std::shared_ptr<app::shelter::Shelter> app::shelter::Shelter::create() {
    return std::make_shared<CppShelter>();
}

std::int32_t app::shelter::Shelter::alive() {
    return CppShelter::alive();
}

std::shared_ptr<app::shelter::Clinic> app::shelter::Clinic::create() {
    return Clinic::wrap(std::make_shared<CppClinic>());
}

std::shared_ptr<app::shelter::Clinic> app::shelter::Clinic::shared() {
    static const auto instance = Clinic::wrap(std::make_shared<CppClinic>());
    return instance;
}

std::int32_t app::shelter::Clinic::opened() {
    return CppClinic::opened();
}

void app::shelter::Setup::install() {
    polyglue::ServiceRegistry::set<Clinic>(std::make_shared<CppClinic>());
}

// C++ looks the groomer up before Kotlin ever touches it. Its first call creates the Kotlin groomer the IDL names and waits for its async answer.
std::int32_t app::shelter::Setup::verifyGroomer() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    return groomer->groom("rex").get() == "groomed rex" ? 1 : 0;
}
