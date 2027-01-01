#include <arithmetic/ArithmeticFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "arithmetic-providers.h"

using polyglue::example::FixtureStatus;

void arithmetic::ArithmeticFixture::setNative() {
    FixtureStatus::require(arithmetic_providers_set_service());
}

void arithmetic::ArithmeticFixture::verify() {
    FixtureStatus::require(arithmetic_providers_verify_service());
}
