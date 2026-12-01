#include "../../apple/fixture-status.hpp"
#include "../managed-fixture.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void preferences::PreferencesFixture::install() {
    FixtureStatus::require(polyglue_optional_fixture_set_service());
}

void preferences::PreferencesFixture::verify() {
    FixtureStatus::require(polyglue_optional_fixture_verify_service());
}
