#include "../../apple/fixture-status.hpp"
#include "../calculator-interop.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void calculator::CalculatorFixture::install() {
    FixtureStatus::require(set_cpp_calculator_service());
}

void calculator::CalculatorFixture::verify() {
    FixtureStatus::require(verify_calculator_service());
}
