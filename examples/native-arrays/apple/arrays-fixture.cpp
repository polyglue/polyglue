#include <arrays/ArraysFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../array-provider.h"

using polyglue::example::FixtureStatus;

void arrays::ArraysFixture::setService() {
    FixtureStatus::require(array_provider_set_service());
}

bool arrays::ArraysFixture::verify() {
    return array_provider_check_service() == 1;
}
