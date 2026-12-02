#include "../../fixture-status.hpp"
#include "options-fixture.h"
#include "objc-options.hpp"

void objc_options::OptionsFixture::setService() {
    polyglue::example::FixtureStatus::require(polyglue_fixture_set_options());
}
