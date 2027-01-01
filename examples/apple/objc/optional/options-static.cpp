#include "../../fixture-status.hpp"
#include "options-fixture.h"
#include <options/OptionsFixture.hpp>

void options::OptionsFixture::setService() {
    polyglue::example::FixtureStatus::require(polyglue_fixture_set_options());
}
