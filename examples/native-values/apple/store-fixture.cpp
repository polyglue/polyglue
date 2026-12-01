#include "../../apple/fixture-status.hpp"
#include "../values-interop.h"
#include "polyglue-native.hpp"

using polyglue::example::FixtureStatus;

void messages::StoreFixture::install() {
    FixtureStatus::require(set_cpp_value_store_service());
}

void messages::StoreFixture::verify() {
    FixtureStatus::require(verify_value_store_service());
}
