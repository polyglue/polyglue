#include "../../apple/fixture-status.hpp"
#include "../array-provider.h"
#include "arrays.hpp"

using polyglue::example::FixtureStatus;

void arrays::ArraysFixture::setService() {
    FixtureStatus::require(polyglue_fixture_array_set_service());
}

bool arrays::ArraysFixture::verify() {
    return polyglue_fixture_array_check_service() == 1;
}
