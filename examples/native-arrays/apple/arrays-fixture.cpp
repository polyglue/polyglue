#include "../../apple/fixture-status.hpp"
#include "../array-provider.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void arrays::ArraysFixture::install() {
    FixtureStatus::require(polyglue_fixture_array_set_service());
}

bool arrays::ArraysFixture::verify() {
    return polyglue_fixture_array_check_service() == 1;
}
