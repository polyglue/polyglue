#include "../../apple/fixture-status.hpp"
#include "../modes-interop.h"
#include "modes.hpp"

using polyglue::example::FixtureStatus;

void modes::ConfigurationFixture::setService() {
    FixtureStatus::require(set_cpp_configuration_service());
}

void modes::ConfigurationFixture::verify() {
    FixtureStatus::require(verify_configuration_service());
}
