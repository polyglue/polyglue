#include <preferences/PreferencesFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../managed-fixture.h"

using polyglue::example::FixtureStatus;

void preferences::PreferencesFixture::setService() {
    FixtureStatus::require(polyglue_optional_fixture_set_service());
}

void preferences::PreferencesFixture::verify() {
    FixtureStatus::require(polyglue_optional_fixture_verify_service());
}
