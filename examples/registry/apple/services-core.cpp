#include "../../apple/fixture-status.hpp"
#include "../native/services-core.h"
#include <services/Badge.hpp>
#include <services/DeviceName.hpp>
#include <services/ServicesCore.hpp>
#include <services/StatusBar.hpp>

#include <polyglue/service-registry.hpp>
#include <string>

using polyglue::example::FixtureStatus;

void services::ServicesCore::start() {
    FixtureStatus::require(services_start());
}

void services::ServicesCore::playMedia(std::string url) {
    FixtureStatus::require(services_play_media(url.c_str()));
}

std::string services::ServicesCore::deviceName() {
    return polyglue::ServiceRegistry::get<services::DeviceName>()->name();
}

std::string services::ServicesCore::statusTitle() {
    return polyglue::ServiceRegistry::get<services::StatusBar>()->title();
}

std::string services::ServicesCore::badgeLabel() {
    return polyglue::ServiceRegistry::get<services::Badge>()->label();
}
