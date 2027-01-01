#include <household/ConfigurationFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../household-interop.h"

using polyglue::example::FixtureStatus;

void household::ConfigurationFixture::setService() {
    FixtureStatus::require(set_cpp_configuration_service());
}

void household::ConfigurationFixture::verify() {
    FixtureStatus::require(verify_configuration_service());
}
