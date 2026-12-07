#include "../../apple/fixture-status.hpp"
#include "../household-interop.h"
#include "household.hpp"

using polyglue::example::FixtureStatus;

void household::ConfigurationFixture::setService() {
    FixtureStatus::require(set_cpp_configuration_service());
}

void household::ConfigurationFixture::verify() {
    FixtureStatus::require(verify_configuration_service());
}
