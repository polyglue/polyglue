#include "../../apple/fixture-status.hpp"
#include "../native/services-core.h"
#include "polyglue-native.hpp"

#include <string>

using polyglue::example::FixtureStatus;

void services::ServicesCore::start() {
    FixtureStatus::require(services_start());
}

void services::ServicesCore::playMedia(std::string url) {
    FixtureStatus::require(services_play_media(url.c_str()));
}
