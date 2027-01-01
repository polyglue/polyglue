#include <calculator/CalculatorFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../calculator-interop.h"

using polyglue::example::FixtureStatus;

void calculator::CalculatorFixture::setService() {
    FixtureStatus::require(set_cpp_calculator_service());
}

void calculator::CalculatorFixture::verify() {
    FixtureStatus::require(verify_calculator_service());
}
