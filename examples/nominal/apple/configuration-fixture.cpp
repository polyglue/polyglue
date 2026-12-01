#include "../../apple/fixture-status.hpp"
#include "../modes-interop.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void modes::ConfigurationFixture::install() {
    FixtureStatus::require(set_cpp_configuration_service());
}

void modes::ConfigurationFixture::verify() {
    FixtureStatus::require(verify_configuration_service());
}
