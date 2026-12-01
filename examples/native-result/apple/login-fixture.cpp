#include "../../apple/fixture-status.hpp"
#include "../managed-fixture.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void auth::LoginFixture::install() {
    FixtureStatus::require(polyglue_result_fixture_set_service());
}

void auth::LoginFixture::verify() {
    FixtureStatus::require(polyglue_result_fixture_verify_service());
}
