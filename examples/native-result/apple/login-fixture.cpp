#include "../../apple/fixture-status.hpp"
#include "../managed-fixture.h"
#include "auth.hpp"

using polyglue::example::FixtureStatus;

void auth::LoginFixture::setService() {
    FixtureStatus::require(polyglue_result_fixture_set_service());
}

void auth::LoginFixture::verify() {
    FixtureStatus::require(polyglue_result_fixture_verify_service());
}
