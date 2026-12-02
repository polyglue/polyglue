#include "../../fixture-status.hpp"
#include "options-fixture.h"
#include "objc-options.hpp"

void objc_options::OptionsFixture::install() {
    polyglue::example::FixtureStatus::require(polyglue_fixture_set_options());
}
